/**
 * @file FormulaFunctions.cpp
 * @brief Extended built-in spreadsheet function library for lookup, statistics,
 *        logic, math, text ETL, date/time, information, and financial evaluation.
 */

#include "FormulaEvalInternal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <ctime>

namespace ox::sheet::detail {
namespace {

constexpr uint32_t kMaxArrayCells = 65536u;
constexpr double kPi = 3.14159265358979323846;

bool is_truthy_arr_elem(const FormulaValue& v, bool& out, bool& is_err) noexcept {
    is_err = (v.kind == FormulaValue::Kind::Error);
    if (is_err) { out = false; return false; }
    bool ok = false;
    out = to_bool(v, ok);
    return ok;
}

auto collect_numbers(ExtendedEvalState& st, const Vec<FormulaArrayValue>& args, std::size_t start_idx,
                     Vec<double>& out, FormulaValue& err_out) noexcept -> Expected<bool> {
    for (std::size_t i = start_idx; i < args.size(); ++i) {
        if (args[i].omitted) continue;
        const bool is_sc = args[i].is_scalar();
        for (std::size_t j = 0; j < args[i].cells.size(); ++j) {
            if (auto r = st.step(); !r) return std::unexpected(r.error());
            const auto& v = args[i].cells[j];
            if (v.kind == FormulaValue::Kind::Error) { err_out = v; return false; }
            if (v.kind == FormulaValue::Kind::Number) {
                if (!std::isfinite(v.number)) { err_out = FormulaValue::make_error("#NUM!"); return false; }
                if (!out.push(v.number)) return budget;
            } else if (is_sc && v.kind != FormulaValue::Kind::Blank) {
                bool ok = false;
                const double d = to_number(v, ok);
                if (!ok) { err_out = FormulaValue::make_error("#VALUE!"); return false; }
                if (!std::isfinite(d)) { err_out = FormulaValue::make_error("#NUM!"); return false; }
                if (!out.push(d)) return budget;
            }
        }
    }
    return true;
}

bool compute_variance(const Vec<double>& vals, bool is_sample, double& out_var) noexcept {
    const std::size_t n = vals.size();
    if (is_sample ? (n < 2) : (n < 1)) return false;
    double mean = 0.0;
    for (std::size_t i = 0; i < n; ++i) mean += vals[i];
    mean /= static_cast<double>(n);
    double ss = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double d = vals[i] - mean;
        ss += d * d;
    }
    const double denom = static_cast<double>(is_sample ? (n - 1) : n);
    bool finite = false;
    out_var = canonicalize_sheet_number(ss / denom, finite);
    return finite;
}

bool round_directed(double x, double digits_d, bool away_from_zero, double& out) noexcept {
    if (!std::isfinite(x) || !std::isfinite(digits_d)) return false;
    const double t = std::trunc(digits_d);
    if (x == 0.0) { out = 0.0; return true; }
    if (t > 308.0) { out = normalize_zero(x); return true; }
    if (t < -308.0) {
        if (!away_from_zero) { out = 0.0; return true; }
        return false;
    }
    const int digits = static_cast<int>(t);
    const double mag = std::fabs(x);
    const double factor = std::pow(10.0, static_cast<double>(std::abs(digits)));
    if (!std::isfinite(factor) || factor == 0.0) return false;
    double r_mag = 0.0;
    if (digits >= 0) {
        const double scaled = mag * factor;
        if (!std::isfinite(scaled)) { out = normalize_zero(x); return true; }
        const double eps = 1e-13 * (std::max)(1.0, scaled);
        r_mag = (away_from_zero ? std::ceil(scaled - eps) : std::floor(scaled + eps)) / factor;
    } else {
        const double scaled = mag / factor;
        const double eps = 1e-13 * (std::max)(1.0, scaled);
        r_mag = (away_from_zero ? std::ceil(scaled - eps) : std::floor(scaled + eps)) * factor;
    }
    bool finite = false;
    out = canonicalize_sheet_number((x < 0.0) ? -r_mag : r_mag, finite);
    return finite;
}

bool is_leap_year(int64_t y) noexcept {
    return (y % 4 == 0) && ((y % 100 != 0) || (y % 400 == 0));
}

int days_in_excel_month(int64_t y, int32_t m, bool date1904) noexcept {
    static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1 || m > 12) return 30;
    if (!date1904 && y == 1900 && m == 2) return 29;
    if (m == 2 && is_leap_year(y)) return 29;
    return kDays[m - 1];
}

bool is_holiday(int64_t day_serial, const FormulaArrayValue* hols) noexcept {
    if (!hols) return false;
    for (std::size_t i = 0; i < hols->cells.size(); ++i) {
        const auto& v = hols->cells[i];
        if (v.kind == FormulaValue::Kind::Number && std::isfinite(v.number)) {
            if (static_cast<int64_t>(std::floor(v.number)) == day_serial) return true;
        }
    }
    return false;
}

bool is_business_day(int64_t day_serial, bool date1904, const FormulaArrayValue* hols) noexcept {
    int32_t wd2 = 0; // 1=Mon..7=Sun
    if (!serial_to_weekday(static_cast<double>(day_serial), date1904, 2, wd2)) return false;
    if (wd2 == 6 || wd2 == 7) return false;
    return !is_holiday(day_serial, hols);
}

bool parse_value_text(Text raw, double& out) noexcept {
    while (!raw.empty() && (raw.front() == ' ' || raw.front() == '\t')) raw.remove_prefix(1);
    while (!raw.empty() && (raw.back() == ' ' || raw.back() == '\t')) raw.remove_suffix(1);
    if (raw.empty()) return false;
    bool neg = false;
    if (raw.front() == '(' && raw.back() == ')' && raw.size() >= 2) {
        neg = true;
        raw.remove_prefix(1);
        raw.remove_suffix(1);
        while (!raw.empty() && raw.front() == ' ') raw.remove_prefix(1);
        while (!raw.empty() && raw.back() == ' ') raw.remove_suffix(1);
    }
    if (!raw.empty() && raw.front() == '$') raw.remove_prefix(1);
    else if (!raw.empty() && (raw.front() == '-' || raw.front() == '+')) {
        if (raw.front() == '-') neg = !neg;
        raw.remove_prefix(1);
        if (!raw.empty() && raw.front() == '$') raw.remove_prefix(1);
    }
    bool pct = false;
    if (!raw.empty() && raw.back() == '%') { pct = true; raw.remove_suffix(1); }
    char buf[128];
    std::size_t len = 0;
    if (neg) buf[len++] = '-';
    for (std::size_t i = 0; i < raw.size(); ++i) {
        const char ch = raw[i];
        if (ch == ',') continue;
        if (len + 1 >= sizeof(buf)) return false;
        buf[len++] = ch;
    }
    double v = 0.0;
    if (!parse_double(Text(buf, len), v)) return false;
    if (pct) v /= 100.0;
    bool finite = false;
    out = canonicalize_sheet_number(v, finite);
    return finite;
}

bool get_utc_now_tm(std::tm& out_tm) noexcept {
    const std::time_t now = std::time(nullptr);
    if (now == static_cast<std::time_t>(-1)) return false;
#if defined(_WIN32)
    return gmtime_s(&out_tm, &now) == 0;
#else
    return gmtime_r(&now, &out_tm) != nullptr;
#endif
}

template<class Fn>
auto eval_broadcast_1(ExtendedEvalState& st, const FormulaArrayValue& a0,
                      FormulaArrayValue& out, Fn&& fn) noexcept -> Expected<void> {
    if (a0.is_scalar()) {
        FormulaValue fv{};
        if (auto r = fn(scalar_of(a0), fv); !r) return r;
        return make_scalar(st.env, fv, out, a0.unknown_function);
    }
    out.cells.clear();
    out.rows = a0.rows;
    out.cols = a0.cols;
    out.unknown_function = a0.unknown_function;
    out.omitted = false;
    if (auto res = out.cells.reserve(a0.cells.size()); !res) return std::unexpected(res.error());
    for (std::size_t i = 0; i < a0.cells.size(); ++i) {
        if (auto r = st.step(); !r) return r;
        FormulaValue fv{};
        if (auto r = fn(a0.cells[i], fv); !r) return r;
        if (auto p = out.cells.push(fv); !p) return std::unexpected(p.error());
    }
    return {};
}

template<class Fn>
auto eval_broadcast_2(ExtendedEvalState& st, const FormulaArrayValue& a0, const FormulaArrayValue& a1,
                      FormulaArrayValue& out, Fn&& fn) noexcept -> Expected<void> {
    const bool unk = a0.unknown_function || a1.unknown_function;
    if (a0.is_scalar() && a1.is_scalar()) {
        FormulaValue fv{};
        if (auto r = fn(scalar_of(a0), scalar_of(a1), fv); !r) return r;
        return make_scalar(st.env, fv, out, unk);
    }
    const uint32_t out_r = (std::max)(a0.rows, a1.rows);
    const uint32_t out_c = (std::max)(a0.cols, a1.cols);
    if (uint64_t(out_r) * uint64_t(out_c) > kMaxArrayCells) return std::unexpected(InternalError::SecurityLimit);
    out.cells.clear();
    out.rows = out_r;
    out.cols = out_c;
    out.unknown_function = unk;
    out.omitted = false;
    if (auto res = out.cells.reserve(size_t(out_r) * size_t(out_c)); !res) return std::unexpected(res.error());
    for (uint32_t r = 0; r < out_r; ++r) {
        for (uint32_t c = 0; c < out_c; ++c) {
            if (auto s = st.step(); !s) return s;
            const bool ok0 = (a0.rows == 1 || r < a0.rows) && (a0.cols == 1 || c < a0.cols);
            const bool ok1 = (a1.rows == 1 || r < a1.rows) && (a1.cols == 1 || c < a1.cols);
            FormulaValue fv{};
            if (!ok0 || !ok1) fv = FormulaValue::make_error("#N/A");
            else {
                const auto& v0 = a0.cells[size_t(a0.rows == 1 ? 0u : r) * a0.cols + (a0.cols == 1 ? 0u : c)];
                const auto& v1 = a1.cells[size_t(a1.rows == 1 ? 0u : r) * a1.cols + (a1.cols == 1 ? 0u : c)];
                if (auto e = fn(v0, v1, fv); !e) return e;
            }
            if (auto p = out.cells.push(fv); !p) return std::unexpected(p.error());
        }
    }
    return {};
}

// Shared exact-or-binary-or-approx lookup helper for XMATCH.
auto find_match_pos(ExtendedEvalState& st, const FormulaValue& lv, const FormulaArrayValue& la,
                    int64_t match_mode, int64_t search_mode, uint32_t& out_hit, bool& found) noexcept
    -> Expected<void> {
    found = false;
    const uint32_t len = static_cast<uint32_t>(la.cells.size());
    out_hit = len;
    if (len == 0) return {};

    if (match_mode == 0 && (search_mode == 2 || search_mode == -2)) {
        const bool asc = (search_mode == 2);
        uint32_t lo = 0, hi = len;
        while (lo < hi) {
            if (auto s = st.step(); !s) return s;
            const uint32_t mid = lo + (hi - lo) / 2u;
            const int cmp = compare_excel_order(la.cells[mid], lv);
            if (cmp == 0) { out_hit = mid; found = true; return {}; }
            if (asc ? (cmp < 0) : (cmp > 0)) lo = mid + 1u;
            else hi = mid;
        }
        return {};
    }
    if (match_mode == 0 || match_mode == 2) {
        const bool rev = (search_mode == -1);
        Text pat;
        if (match_mode == 2) {
            auto pt = to_text(st.env, st.strings, lv);
            if (!pt) return std::unexpected(pt.error());
            pat = *pt;
        }
        for (uint32_t k = 0; k < len; ++k) {
            if (auto s = st.step(); !s) return s;
            const uint32_t idx = rev ? (len - 1u - k) : k;
            const auto& cand = la.cells[idx];
            bool hit = false;
            if (match_mode == 0) hit = formula_values_equal(cand, lv);
            else {
                auto ct = to_text(st.env, st.strings, cand);
                if (!ct) return std::unexpected(ct.error());
                hit = match_wildcard_ci(pat, *ct);
            }
            if (hit) { out_hit = idx; found = true; return {}; }
        }
        return {};
    }
    const bool want_smaller = (match_mode == -1);
    const bool rev = (search_mode == -1);
    if (search_mode == 2 || search_mode == -2) {
        const bool asc = (search_mode == 2);
        uint32_t lo = 0, hi = len;
        while (lo < hi) {
            if (auto s = st.step(); !s) return s;
            const uint32_t mid = lo + (hi - lo) / 2u;
            const int cmp = compare_excel_order(la.cells[mid], lv);
            if (cmp == 0) { out_hit = mid; found = true; return {}; }
            if (asc ? (cmp < 0) : (cmp > 0)) lo = mid + 1u;
            else hi = mid;
        }
        if (asc) {
            if (want_smaller && lo > 0) { out_hit = lo - 1u; found = true; }
            else if (!want_smaller && lo < len) { out_hit = lo; found = true; }
        } else {
            if (want_smaller && lo < len) { out_hit = lo; found = true; }
            else if (!want_smaller && lo > 0) { out_hit = lo - 1u; found = true; }
        }
        return {};
    }
    for (uint32_t k = 0; k < len; ++k) {
        if (auto s = st.step(); !s) return s;
        const uint32_t idx = rev ? (len - 1u - k) : k;
        const auto& cand = la.cells[idx];
        if (cand.kind == FormulaValue::Kind::Blank || cand.kind == FormulaValue::Kind::Error) continue;
        if (cand.kind != lv.kind) continue;
        const int cmp = compare_excel_order(cand, lv);
        if (cmp == 0) { out_hit = idx; found = true; return {}; }
        if (want_smaller && cmp < 0) {
            if (!found || compare_excel_order(cand, la.cells[out_hit]) > 0) { out_hit = idx; found = true; }
        } else if (!want_smaller && cmp > 0) {
            if (!found || compare_excel_order(cand, la.cells[out_hit]) < 0) { out_hit = idx; found = true; }
        }
    }
    return {};
}

// Find Nth occurrence (1-based; negative counts from end) of delim inside text.
bool find_delim_instance(Text hay, Text delim, int64_t inst, bool case_insensitive,
                         std::size_t& out_pos) noexcept {
    if (inst == 0) return false;
    if (delim.empty()) {
        out_pos = (inst > 0) ? 0u : hay.size();
        return true;
    }
    const bool from_end = inst < 0;
    const int64_t target = from_end ? -inst : inst;
    auto matches_at = [&](std::size_t p) noexcept -> bool {
        if (p + delim.size() > hay.size()) return false;
        const Text sub = hay.substr(p, delim.size());
        return case_insensitive ? eq_ascii(sub, delim) : (sub == delim);
    };
    int64_t seen = 0;
    if (!from_end) {
        for (std::size_t p = 0; p + delim.size() <= hay.size(); ++p) {
            if (matches_at(p)) {
                if (++seen == target) { out_pos = p; return true; }
            }
        }
    } else {
        for (std::size_t p = hay.size() - delim.size() + 1; p > 0; --p) {
            if (matches_at(p - 1)) {
                if (++seen == target) { out_pos = p - 1; return true; }
            }
        }
    }
    return false;
}

// Multi-criteria aggregation helper for SUMIF, AVERAGEIF, AVERAGEIFS, MAXIFS, MINIFS.
enum class CondAggKind : uint8_t { Sum, Avg, Max, Min };

auto eval_cond_agg(ExtendedEvalState& st, const FormulaArrayValue& val_rng,
                   const Vec<FormulaArrayValue>& args, std::size_t pair_start,
                   std::size_t n_pairs, CondAggKind kind, FormulaArrayValue& out) noexcept -> Expected<void> {
    const uint32_t vr = val_rng.rows, vc = val_rng.cols;
    for (std::size_t p = 0; p < n_pairs; ++p) {
        const auto& cr = args[pair_start + p * 2];
        if (cr.rows != vr || cr.cols != vc) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
    }
    uint32_t out_r = 1, out_c = 1;
    for (std::size_t p = 0; p < n_pairs; ++p) {
        const auto& crit = args[pair_start + p * 2 + 1];
        if (crit.rows > out_r) out_r = crit.rows;
        if (crit.cols > out_c) out_c = crit.cols;
    }
    if (uint64_t(out_r) * uint64_t(out_c) > kMaxArrayCells) return std::unexpected(InternalError::SecurityLimit);
    out.cells.clear();
    out.rows = out_r;
    out.cols = out_c;
    out.unknown_function = false;
    out.omitted = false;
    if (auto res = out.cells.reserve(size_t(out_r) * size_t(out_c)); !res) return std::unexpected(res.error());
    const std::size_t total = val_rng.cells.size();
    for (uint32_t r = 0; r < out_r; ++r) {
        for (uint32_t c = 0; c < out_c; ++c) {
            if (auto s = st.step(); !s) return s;
            bool shape_ok = true;
            for (std::size_t p = 0; p < n_pairs; ++p) {
                const auto& crit = args[pair_start + p * 2 + 1];
                if ((crit.rows != 1 && r >= crit.rows) || (crit.cols != 1 && c >= crit.cols)) {
                    shape_ok = false;
                    break;
                }
            }
            if (!shape_ok) {
                if (auto pu = out.cells.push(FormulaValue::make_error("#N/A")); !pu) return std::unexpected(pu.error());
                continue;
            }
            double sum = 0.0, best = 0.0;
            uint64_t cnt = 0;
            bool err_hit = false;
            FormulaValue err_val{};
            for (std::size_t idx = 0; idx < total; ++idx) {
                bool ok_all = true;
                for (std::size_t p = 0; p < n_pairs; ++p) {
                    const auto& rng = args[pair_start + p * 2];
                    const auto& crit = args[pair_start + p * 2 + 1];
                    const uint32_t rr = (crit.rows == 1) ? 0u : r;
                    const uint32_t cc = (crit.cols == 1) ? 0u : c;
                    if (!matches_criteria(rng.cells[idx], crit.cells[size_t(rr) * crit.cols + cc])) {
                        ok_all = false;
                        break;
                    }
                }
                if (!ok_all) continue;
                const auto& vv = val_rng.cells[idx];
                if (vv.kind == FormulaValue::Kind::Error) { err_hit = true; err_val = vv; break; }
                if (vv.kind == FormulaValue::Kind::Number) {
                    if (kind == CondAggKind::Sum || kind == CondAggKind::Avg) sum += vv.number;
                    else if (cnt == 0 || (kind == CondAggKind::Max ? (vv.number > best) : (vv.number < best))) best = vv.number;
                    ++cnt;
                }
            }
            FormulaValue fv{};
            if (err_hit) fv = err_val;
            else if (kind == CondAggKind::Sum) {
                bool finite = false;
                const double res = canonicalize_sheet_number(sum, finite);
                fv = finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!");
            } else if (kind == CondAggKind::Avg) {
                if (cnt == 0) fv = FormulaValue::make_error("#DIV/0!");
                else {
                    bool finite = false;
                    const double res = canonicalize_sheet_number(sum / static_cast<double>(cnt), finite);
                    fv = finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!");
                }
            } else {
                fv = FormulaValue::make_number(cnt > 0 ? best : 0.0);
            }
            if (auto pu = out.cells.push(fv); !pu) return std::unexpected(pu.error());
        }
    }
    return {};
}

} // namespace

auto eval_extended_function(ExtendedEvalState& st, Text fn_name,
                            const Vec<FormulaArrayValue>& args,
                            FormulaArrayValue& out, bool& handled) noexcept -> Expected<void> {
    handled = true;

    // -------------------------------------------------------------------------
    // Lookup & Reference
    // -------------------------------------------------------------------------
    if (eq_ascii(fn_name, "VLOOKUP") || eq_ascii(fn_name, "HLOOKUP")) {
        const bool is_v = eq_ascii(fn_name, "VLOOKUP");
        if (args.size() < 3 || args.size() > 4) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue lv = scalar_of(args[0]);
        if (lv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, lv, out);
        const auto& tbl = args[1];
        const FormulaValue iv = scalar_of(args[2]);
        if (iv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, iv, out);
        bool oki = false;
        const double id = to_number(iv, oki);
        if (!oki || !std::isfinite(id)) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const int64_t idx1 = static_cast<int64_t>(std::trunc(id));
        const int64_t max_idx = static_cast<int64_t>(is_v ? tbl.cols : tbl.rows);
        if (idx1 < 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        if (idx1 > max_idx) return make_scalar(st.env, FormulaValue::make_error("#REF!"), out);
        bool approx = true;
        if (args.size() == 4 && !args[3].omitted && scalar_of(args[3]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue av = scalar_of(args[3]);
            if (av.kind == FormulaValue::Kind::Error) return make_scalar(st.env, av, out);
            bool oka = false;
            approx = to_bool(av, oka);
            if (!oka) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        const uint32_t count = is_v ? tbl.rows : tbl.cols;
        auto key_at = [&](uint32_t k) noexcept -> const FormulaValue& {
            return is_v ? tbl.cells[size_t(k) * tbl.cols] : tbl.cells[k];
        };
        auto val_at = [&](uint32_t k) noexcept -> const FormulaValue& {
            return is_v ? tbl.cells[size_t(k) * tbl.cols + static_cast<uint32_t>(idx1 - 1)]
                        : tbl.cells[size_t(idx1 - 1) * tbl.cols + k];
        };
        if (!approx) {
            const bool use_wc = (lv.kind == FormulaValue::Kind::Text && has_wildcard(lv.text));
            for (uint32_t k = 0; k < count; ++k) {
                if (auto s = st.step(); !s) return s;
                const auto& cand = key_at(k);
                const bool hit = (use_wc && cand.kind == FormulaValue::Kind::Text)
                                     ? match_wildcard_ci(lv.text, cand.text)
                                     : formula_values_equal(cand, lv);
                if (hit) return make_scalar(st.env, val_at(k), out);
            }
            return make_scalar(st.env, FormulaValue::make_error("#N/A"), out);
        }
        uint32_t best = count;
        for (uint32_t k = 0; k < count; ++k) {
            if (auto s = st.step(); !s) return s;
            const auto& cand = key_at(k);
            if (cand.kind == FormulaValue::Kind::Blank || cand.kind == FormulaValue::Kind::Error) continue;
            if (cand.kind != lv.kind) continue;
            const int cmp = compare_excel_order(cand, lv);
            if (cmp == 0) return make_scalar(st.env, val_at(k), out);
            if (cmp < 0) best = k;
            else break;
        }
        if (best == count) return make_scalar(st.env, FormulaValue::make_error("#N/A"), out);
        return make_scalar(st.env, val_at(best), out);
    }

    if (eq_ascii(fn_name, "XMATCH")) {
        if (args.size() < 2 || args.size() > 4) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue lv = scalar_of(args[0]);
        if (lv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, lv, out);
        const auto& la = args[1];
        if (la.rows != 1 && la.cols != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        int64_t match_mode = 0, search_mode = 1;
        if (args.size() >= 3 && !args[2].omitted && scalar_of(args[2]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue mv = scalar_of(args[2]);
            if (mv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, mv, out);
            bool ok = false;
            if (!double_to_i64_in_range(to_number(mv, ok), -1, 2, match_mode) || !ok) {
                return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
            }
        }
        if (args.size() >= 4 && !args[3].omitted && scalar_of(args[3]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue sv = scalar_of(args[3]);
            if (sv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, sv, out);
            bool ok = false;
            if (!double_to_i64_in_range(to_number(sv, ok), -2, 2, search_mode) || !ok || search_mode == 0) {
                return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
            }
        }
        if (match_mode == 2 && (search_mode == 2 || search_mode == -2)) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        uint32_t hit = 0;
        bool found = false;
        if (auto r = find_match_pos(st, lv, la, match_mode, search_mode, hit, found); !r) return r;
        if (!found) return make_scalar(st.env, FormulaValue::make_error("#N/A"), out);
        return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(hit + 1u)), out);
    }

    if (eq_ascii(fn_name, "CHOOSE")) {
        if (args.size() < 2) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue iv = scalar_of(args[0]);
        if (iv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, iv, out);
        bool ok = false;
        int64_t idx = 0;
        if (!double_to_i64_in_range(to_number(iv, ok), 1, static_cast<int64_t>(args.size() - 1), idx) || !ok) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        return copy_array(args[static_cast<std::size_t>(idx)], out);
    }

    if (eq_ascii(fn_name, "COLUMN")) {
        if (args.size() == 0) {
            return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(st.ctx.current_col0() + 1u)), out);
        }
        if (args.size() == 1 && args[0].has_ref_col) {
            return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(args[0].ref_col0 + 1u)), out);
        }
        return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
    }

    if (eq_ascii(fn_name, "ROWS") || eq_ascii(fn_name, "COLUMNS")) {
        if (args.size() != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const uint32_t v = eq_ascii(fn_name, "ROWS") ? args[0].rows : args[0].cols;
        return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(v)), out);
    }

    if (eq_ascii(fn_name, "SORT")) {
        if (args.size() < 1 || args.size() > 4) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const auto& arr = args[0];
        if (arr.rows == 0 || arr.cols == 0) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        int64_t sort_idx = 1, sort_order = 1;
        bool by_col = false;
        if (args.size() >= 2 && !args[1].omitted && scalar_of(args[1]).kind != FormulaValue::Kind::Blank) {
            bool ok = false;
            const double d = to_number(scalar_of(args[1]), ok);
            if (!ok || !std::isfinite(d)) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
            sort_idx = static_cast<int64_t>(std::trunc(d));
        }
        if (args.size() >= 3 && !args[2].omitted && scalar_of(args[2]).kind != FormulaValue::Kind::Blank) {
            bool ok = false;
            const double d = to_number(scalar_of(args[2]), ok);
            if (!ok || !double_to_i64_in_range(d, -1, 1, sort_order) || sort_order == 0) {
                return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
            }
        }
        if (args.size() >= 4 && !args[3].omitted && scalar_of(args[3]).kind != FormulaValue::Kind::Blank) {
            bool ok = false;
            by_col = to_bool(scalar_of(args[3]), ok);
            if (!ok) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        const uint32_t count = by_col ? arr.cols : arr.rows;
        const uint32_t width = by_col ? arr.rows : arr.cols;
        if (sort_idx < 1 || sort_idx > static_cast<int64_t>(width)) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        const uint32_t key_off = static_cast<uint32_t>(sort_idx - 1);
        Vec<uint32_t> perm(st.env.memory, Budget::staging);
        if (auto r = perm.reserve(count); !r) return std::unexpected(r.error());
        for (uint32_t i = 0; i < count; ++i) if (!perm.push(i)) return budget;
        const bool desc = (sort_order < 0);
        std::stable_sort(perm.data(), perm.data() + perm.size(), [&](uint32_t a, uint32_t b) {
            const auto& va = by_col ? arr.cells[size_t(key_off) * arr.cols + a]
                                    : arr.cells[size_t(a) * arr.cols + key_off];
            const auto& vb = by_col ? arr.cells[size_t(key_off) * arr.cols + b]
                                    : arr.cells[size_t(b) * arr.cols + key_off];
            if (va.kind == FormulaValue::Kind::Blank && vb.kind == FormulaValue::Kind::Blank) return false;
            if (va.kind == FormulaValue::Kind::Blank) return false; // Blanks always sort last in Excel.
            if (vb.kind == FormulaValue::Kind::Blank) return true;
            const int cmp = compare_excel_order(va, vb);
            return desc ? (cmp > 0) : (cmp < 0);
        });
        out.cells.clear();
        out.rows = arr.rows;
        out.cols = arr.cols;
        out.unknown_function = false;
        out.omitted = false;
        if (auto r = out.cells.reserve(arr.cells.size()); !r) return std::unexpected(r.error());
        if (!by_col) {
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t src_r = perm[i];
                for (uint32_t c = 0; c < arr.cols; ++c) {
                    if (auto p = out.cells.push(arr.cells[size_t(src_r) * arr.cols + c]); !p) return std::unexpected(p.error());
                }
            }
        } else {
            for (uint32_t r = 0; r < arr.rows; ++r) {
                for (uint32_t i = 0; i < count; ++i) {
                    const uint32_t src_c = perm[i];
                    if (auto p = out.cells.push(arr.cells[size_t(r) * arr.cols + src_c]); !p) return std::unexpected(p.error());
                }
            }
        }
        return {};
    }

    // -------------------------------------------------------------------------
    // Conditional & Statistical Aggregations
    // -------------------------------------------------------------------------
    if (eq_ascii(fn_name, "SUMIF") || eq_ascii(fn_name, "AVERAGEIF")) {
        if (args.size() < 2 || args.size() > 3) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const CondAggKind kind = eq_ascii(fn_name, "SUMIF") ? CondAggKind::Sum : CondAggKind::Avg;
        const FormulaArrayValue& val_rng = (args.size() == 3 && !args[2].omitted) ? args[2] : args[0];
        return eval_cond_agg(st, val_rng, args, 0, 1, kind, out);
    }

    if (eq_ascii(fn_name, "AVERAGEIFS") || eq_ascii(fn_name, "MAXIFS") || eq_ascii(fn_name, "MINIFS")) {
        if (args.size() < 3 || ((args.size() - 1) % 2) != 0) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        const CondAggKind kind = eq_ascii(fn_name, "AVERAGEIFS") ? CondAggKind::Avg
                               : eq_ascii(fn_name, "MAXIFS") ? CondAggKind::Max
                                                             : CondAggKind::Min;
        return eval_cond_agg(st, args[0], args, 1, (args.size() - 1) / 2, kind, out);
    }

    if (eq_ascii(fn_name, "COUNTBLANK")) {
        if (args.size() != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        uint64_t cnt = 0;
        for (std::size_t i = 0; i < args[0].cells.size(); ++i) {
            const auto& v = args[0].cells[i];
            if (v.kind == FormulaValue::Kind::Blank || (v.kind == FormulaValue::Kind::Text && v.text.empty())) ++cnt;
        }
        return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(cnt)), out);
    }

    if (eq_ascii(fn_name, "MEDIAN")) {
        Vec<double> nums(st.env.memory, Budget::staging);
        FormulaValue err{};
        auto ok = collect_numbers(st, args, 0, nums, err);
        if (!ok) return std::unexpected(ok.error());
        if (!*ok) return make_scalar(st.env, err, out);
        if (nums.size() == 0) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        std::sort(nums.data(), nums.data() + nums.size());
        const std::size_t n = nums.size();
        const double med = (n % 2 == 1) ? nums[n / 2] : 0.5 * (nums[n / 2 - 1] + nums[n / 2]);
        return make_scalar(st.env, FormulaValue::make_number(med), out);
    }

    if (eq_ascii(fn_name, "LARGE") || eq_ascii(fn_name, "SMALL")) {
        if (args.size() != 2) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const bool is_large = eq_ascii(fn_name, "LARGE");
        Vec<FormulaArrayValue> one(st.env.memory, Budget::staging);
        FormulaArrayValue arr_copy(st.env);
        if (auto r = copy_array(args[0], arr_copy); !r) return r;
        if (!one.push(std::move(arr_copy))) return budget;
        Vec<double> nums(st.env.memory, Budget::staging);
        FormulaValue err{};
        auto ok = collect_numbers(st, one, 0, nums, err);
        if (!ok) return std::unexpected(ok.error());
        if (!*ok) return make_scalar(st.env, err, out);
        const FormulaValue kv = scalar_of(args[1]);
        if (kv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, kv, out);
        bool okk = false;
        int64_t k = 0;
        if (!double_to_i64_in_range(to_number(kv, okk), 1, static_cast<int64_t>(nums.size()), k) || !okk) {
            return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        }
        std::sort(nums.data(), nums.data() + nums.size());
        const double res = is_large ? nums[nums.size() - static_cast<std::size_t>(k)]
                                    : nums[static_cast<std::size_t>(k - 1)];
        return make_scalar(st.env, FormulaValue::make_number(res), out);
    }

    if (eq_ascii(fn_name, "RANK") || eq_ascii(fn_name, "RANK.EQ")) {
        if (args.size() < 2 || args.size() > 3) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue nv = scalar_of(args[0]);
        if (nv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, nv, out);
        bool okn = false;
        const double x = to_number(nv, okn);
        if (!okn) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        bool asc = false;
        if (args.size() == 3 && !args[2].omitted && scalar_of(args[2]).kind != FormulaValue::Kind::Blank) {
            bool oko = false;
            const double ord = to_number(scalar_of(args[2]), oko);
            if (!oko) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
            asc = (ord != 0.0);
        }
        bool found = false;
        uint64_t rank = 1;
        for (std::size_t i = 0; i < args[1].cells.size(); ++i) {
            const auto& v = args[1].cells[i];
            if (v.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v, out);
            if (v.kind != FormulaValue::Kind::Number) continue;
            if (std::fabs(v.number - x) <= 1e-12) found = true;
            else if (asc ? (v.number < x) : (v.number > x)) ++rank;
        }
        if (!found) return make_scalar(st.env, FormulaValue::make_error("#N/A"), out);
        return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(rank)), out);
    }

    if (eq_ascii(fn_name, "STDEV") || eq_ascii(fn_name, "STDEV.S") ||
        eq_ascii(fn_name, "STDEVP") || eq_ascii(fn_name, "STDEV.P") ||
        eq_ascii(fn_name, "VAR") || eq_ascii(fn_name, "VAR.S") ||
        eq_ascii(fn_name, "VARP") || eq_ascii(fn_name, "VAR.P")) {
        const bool is_std = eq_ascii(fn_name, "STDEV") || eq_ascii(fn_name, "STDEV.S") ||
                            eq_ascii(fn_name, "STDEVP") || eq_ascii(fn_name, "STDEV.P");
        const bool is_sample = eq_ascii(fn_name, "STDEV") || eq_ascii(fn_name, "STDEV.S") ||
                               eq_ascii(fn_name, "VAR") || eq_ascii(fn_name, "VAR.S");
        Vec<double> nums(st.env.memory, Budget::staging);
        FormulaValue err{};
        auto ok = collect_numbers(st, args, 0, nums, err);
        if (!ok) return std::unexpected(ok.error());
        if (!*ok) return make_scalar(st.env, err, out);
        double var = 0.0;
        if (!compute_variance(nums, is_sample, var)) return make_scalar(st.env, FormulaValue::make_error("#DIV/0!"), out);
        return make_scalar(st.env, FormulaValue::make_number(is_std ? std::sqrt(var) : var), out);
    }

    if (eq_ascii(fn_name, "SUBTOTAL")) {
        if (args.size() < 2) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        bool okf = false;
        int64_t code = 0;
        if (!double_to_i64_in_range(to_number(scalar_of(args[0]), okf), 1, 111, code) || !okf) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        if (code > 100) code -= 100;
        if (code < 1 || code > 11) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        if (code == 3) { // COUNTA
            uint64_t cnt = 0;
            for (std::size_t i = 1; i < args.size(); ++i) {
                for (std::size_t j = 0; j < args[i].cells.size(); ++j) {
                    if (args[i].cells[j].kind != FormulaValue::Kind::Blank) ++cnt;
                }
            }
            return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(cnt)), out);
        }
        Vec<double> nums(st.env.memory, Budget::staging);
        FormulaValue err{};
        auto ok = collect_numbers(st, args, 1, nums, err);
        if (!ok) return std::unexpected(ok.error());
        if (!*ok) return make_scalar(st.env, err, out);
        if (code == 2) return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(nums.size())), out);
        if (code == 9) {
            double s = 0.0;
            for (std::size_t i = 0; i < nums.size(); ++i) s += nums[i];
            return make_scalar(st.env, FormulaValue::make_number(s), out);
        }
        if (code == 1) {
            if (nums.size() == 0) return make_scalar(st.env, FormulaValue::make_error("#DIV/0!"), out);
            double s = 0.0;
            for (std::size_t i = 0; i < nums.size(); ++i) s += nums[i];
            return make_scalar(st.env, FormulaValue::make_number(s / static_cast<double>(nums.size())), out);
        }
        if (code == 4 || code == 5) {
            if (nums.size() == 0) return make_scalar(st.env, FormulaValue::make_number(0.0), out);
            double b = nums[0];
            for (std::size_t i = 1; i < nums.size(); ++i) {
                if (code == 4 ? (nums[i] > b) : (nums[i] < b)) b = nums[i];
            }
            return make_scalar(st.env, FormulaValue::make_number(b), out);
        }
        if (code == 6) {
            double p = 1.0;
            for (std::size_t i = 0; i < nums.size(); ++i) p *= nums[i];
            return make_scalar(st.env, FormulaValue::make_number(nums.size() ? p : 0.0), out);
        }
        double var = 0.0;
        const bool sample = (code == 7 || code == 10);
        if (!compute_variance(nums, sample, var)) return make_scalar(st.env, FormulaValue::make_error("#DIV/0!"), out);
        return make_scalar(st.env, FormulaValue::make_number((code == 7 || code == 8) ? std::sqrt(var) : var), out);
    }

    // -------------------------------------------------------------------------
    // Logic & Error Handling
    // -------------------------------------------------------------------------
    if (eq_ascii(fn_name, "IFNA")) {
        if (args.size() != 2) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        if (args[0].unknown_function) return make_scalar(st.env, scalar_of(args[0]), out, true);
        const FormulaValue v = scalar_of(args[0]);
        if (v.kind == FormulaValue::Kind::Error && eq_ascii(v.text, "#N/A")) return copy_array(args[1], out);
        return copy_array(args[0], out);
    }

    if (eq_ascii(fn_name, "IFS")) {
        if (args.size() < 2 || (args.size() % 2) != 0) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        for (std::size_t i = 0; i < args.size(); i += 2) {
            const FormulaValue cv = scalar_of(args[i]);
            if (cv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, cv, out, args[i].unknown_function);
            bool ok = false;
            const bool b = to_bool(cv, ok);
            if (!ok) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
            if (b) return copy_array(args[i + 1], out);
        }
        return make_scalar(st.env, FormulaValue::make_error("#N/A"), out);
    }

    if (eq_ascii(fn_name, "SWITCH")) {
        if (args.size() < 3) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue expr = scalar_of(args[0]);
        if (expr.kind == FormulaValue::Kind::Error) return make_scalar(st.env, expr, out, args[0].unknown_function);
        const std::size_t rest = args.size() - 1;
        const std::size_t pairs = rest / 2;
        for (std::size_t p = 0; p < pairs; ++p) {
            const FormulaValue cand = scalar_of(args[1 + p * 2]);
            if (formula_values_equal(expr, cand)) return copy_array(args[2 + p * 2], out);
        }
        if ((rest % 2) == 1) return copy_array(args[args.size() - 1], out);
        return make_scalar(st.env, FormulaValue::make_error("#N/A"), out);
    }

    if (eq_ascii(fn_name, "XOR")) {
        uint64_t trues = 0;
        bool saw = false;
        for (std::size_t i = 0; i < args.size(); ++i) {
            for (std::size_t j = 0; j < args[i].cells.size(); ++j) {
                const auto& v = args[i].cells[j];
                if (v.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v, out);
                if (v.kind == FormulaValue::Kind::Blank || v.kind == FormulaValue::Kind::Text) continue;
                bool b = false, is_e = false;
                if (is_truthy_arr_elem(v, b, is_e)) { saw = true; if (b) ++trues; }
            }
        }
        if (!saw) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        return make_scalar(st.env, FormulaValue::make_bool((trues % 2u) == 1u), out);
    }

    if (eq_ascii(fn_name, "TRUE") || eq_ascii(fn_name, "FALSE")) {
        if (args.size() != 0) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        return make_scalar(st.env, FormulaValue::make_bool(eq_ascii(fn_name, "TRUE")), out);
    }

    // -------------------------------------------------------------------------
    // Math & Rounding
    // -------------------------------------------------------------------------
    if (eq_ascii(fn_name, "ROUNDUP") || eq_ascii(fn_name, "ROUNDDOWN") || eq_ascii(fn_name, "TRUNC")) {
        const bool is_trunc = eq_ascii(fn_name, "TRUNC");
        if (is_trunc ? (args.size() < 1 || args.size() > 2) : (args.size() != 2)) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        const bool away = eq_ascii(fn_name, "ROUNDUP");
        const FormulaValue v0 = scalar_of(args[0]);
        if (v0.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v0, out);
        bool ok0 = false, ok1 = true;
        const double x = to_number(v0, ok0);
        double digits = 0.0;
        if (args.size() == 2 && !args[1].omitted) {
            const FormulaValue v1 = scalar_of(args[1]);
            if (v1.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v1, out);
            digits = to_number(v1, ok1);
        }
        if (!ok0 || !ok1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        double res = 0.0;
        if (!round_directed(x, digits, away, res)) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        return make_scalar(st.env, FormulaValue::make_number(res), out);
    }

    if (eq_ascii(fn_name, "CEILING") || eq_ascii(fn_name, "CEILING.MATH") ||
        eq_ascii(fn_name, "FLOOR") || eq_ascii(fn_name, "FLOOR.MATH")) {
        const bool is_ceil = eq_ascii(fn_name, "CEILING") || eq_ascii(fn_name, "CEILING.MATH");
        if (args.size() < 1 || args.size() > 3) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v0 = scalar_of(args[0]);
        if (v0.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v0, out);
        bool ok0 = false;
        const double x = to_number(v0, ok0);
        if (!ok0) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        double sig = 1.0;
        if (args.size() >= 2 && !args[1].omitted && scalar_of(args[1]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue v1 = scalar_of(args[1]);
            if (v1.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v1, out);
            bool ok1 = false;
            sig = to_number(v1, ok1);
            if (!ok1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        if (x == 0.0 || sig == 0.0) return make_scalar(st.env, FormulaValue::make_number(0.0), out);
        const double step_abs = std::fabs(sig);
        const double q = x / step_abs;
        const double res = is_ceil ? (std::ceil(q - 1e-13) * step_abs) : (std::floor(q + 1e-13) * step_abs);
        bool finite = false;
        const double canon = canonicalize_sheet_number(res, finite);
        return make_scalar(st.env, finite ? FormulaValue::make_number(canon) : FormulaValue::make_error("#NUM!"), out);
    }

    if (eq_ascii(fn_name, "SIGN")) {
        if (args.size() != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v = scalar_of(args[0]);
        if (v.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v, out);
        bool ok = false;
        const double x = to_number(v, ok);
        if (!ok) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        return make_scalar(st.env, FormulaValue::make_number(x > 0.0 ? 1.0 : (x < 0.0 ? -1.0 : 0.0)), out);
    }

    if (eq_ascii(fn_name, "PI")) {
        if (args.size() != 0) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        return make_scalar(st.env, FormulaValue::make_number(kPi), out);
    }

    if (eq_ascii(fn_name, "EXP") || eq_ascii(fn_name, "LN") || eq_ascii(fn_name, "LOG10")) {
        if (args.size() != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v = scalar_of(args[0]);
        if (v.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v, out);
        bool ok = false;
        const double x = to_number(v, ok);
        if (!ok) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        double res = 0.0;
        if (eq_ascii(fn_name, "EXP")) res = std::exp(x);
        else {
            if (x <= 0.0) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
            res = eq_ascii(fn_name, "LN") ? std::log(x) : std::log10(x);
        }
        bool finite = false;
        const double canon = canonicalize_sheet_number(res, finite);
        return make_scalar(st.env, finite ? FormulaValue::make_number(canon) : FormulaValue::make_error("#NUM!"), out);
    }

    if (eq_ascii(fn_name, "LOG")) {
        if (args.size() < 1 || args.size() > 2) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v0 = scalar_of(args[0]);
        if (v0.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v0, out);
        bool ok0 = false, ok1 = true;
        const double x = to_number(v0, ok0);
        double base = 10.0;
        if (args.size() == 2 && !args[1].omitted) {
            const FormulaValue v1 = scalar_of(args[1]);
            if (v1.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v1, out);
            base = to_number(v1, ok1);
        }
        if (!ok0 || !ok1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        if (x <= 0.0 || base <= 0.0 || base == 1.0) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        bool finite = false;
        const double canon = canonicalize_sheet_number(std::log(x) / std::log(base), finite);
        return make_scalar(st.env, finite ? FormulaValue::make_number(canon) : FormulaValue::make_error("#NUM!"), out);
    }

    // -------------------------------------------------------------------------
    // Text ETL
    // -------------------------------------------------------------------------
    if (eq_ascii(fn_name, "MID")) {
        if (args.size() != 3) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const auto& a0 = args[0];
        return eval_broadcast_1(st, a0, out, [&](const FormulaValue& tv, FormulaValue& fv) noexcept -> Expected<void> {
            if (tv.kind == FormulaValue::Kind::Error) { fv = tv; return {}; }
            const FormulaValue sv = scalar_of(args[1]), nv = scalar_of(args[2]);
            if (sv.kind == FormulaValue::Kind::Error) { fv = sv; return {}; }
            if (nv.kind == FormulaValue::Kind::Error) { fv = nv; return {}; }
            bool oks = false, okn = false;
            const double sd = to_number(sv, oks), nd = to_number(nv, okn);
            if (!oks || !okn || std::trunc(sd) < 1.0 || std::trunc(nd) < 0.0) {
                fv = FormulaValue::make_error("#VALUE!");
                return {};
            }
            auto t = to_text(st.env, st.strings, tv);
            if (!t) return std::unexpected(t.error());
            const std::size_t s0 = static_cast<std::size_t>(std::trunc(sd)) - 1u;
            const std::size_t cnt = static_cast<std::size_t>(std::trunc(nd));
            auto sub = keep(st.strings, utf8_mid_slice(*t, s0, cnt));
            if (!sub) return std::unexpected(sub.error());
            fv = FormulaValue::make_text(*sub);
            return {};
        });
    }

    if (eq_ascii(fn_name, "FIND")) {
        if (args.size() < 2 || args.size() > 3) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue start_fv = (args.size() == 3 && !args[2].omitted) ? scalar_of(args[2]) : FormulaValue::make_number(1.0);
        return eval_broadcast_2(st, args[0], args[1], out, [&](const FormulaValue& nv, const FormulaValue& hv, FormulaValue& fv) noexcept -> Expected<void> {
            if (nv.kind == FormulaValue::Kind::Error) { fv = nv; return {}; }
            if (hv.kind == FormulaValue::Kind::Error) { fv = hv; return {}; }
            if (start_fv.kind == FormulaValue::Kind::Error) { fv = start_fv; return {}; }
            auto nt = to_text(st.env, st.strings, nv); if (!nt) return std::unexpected(nt.error());
            auto ht = to_text(st.env, st.strings, hv); if (!ht) return std::unexpected(ht.error());
            bool oks = false;
            int64_t s1 = 1;
            if (!double_to_i64_in_range(to_number(start_fv, oks), 1, static_cast<int64_t>(utf8_codepoint_len(*ht)) + 1, s1) || !oks) {
                fv = FormulaValue::make_error("#VALUE!");
                return {};
            }
            if (nt->empty()) { fv = FormulaValue::make_number(static_cast<double>(s1)); return {}; }
            std::size_t bp = 0, cp = 0;
            while (cp + 1 < static_cast<std::size_t>(s1) && bp < ht->size()) { bp = utf8_next(*ht, bp); ++cp; }
            for (; bp < ht->size(); bp = utf8_next(*ht, bp), ++cp) {
                if (ht->size() - bp < nt->size()) break;
                if (ht->substr(bp, nt->size()) == *nt) {
                    fv = FormulaValue::make_number(static_cast<double>(cp + 1));
                    return {};
                }
            }
            fv = FormulaValue::make_error("#VALUE!");
            return {};
        });
    }

    if (eq_ascii(fn_name, "TRIM")) {
        if (args.size() != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        return eval_broadcast_1(st, args[0], out, [&](const FormulaValue& tv, FormulaValue& fv) noexcept -> Expected<void> {
            if (tv.kind == FormulaValue::Kind::Error) { fv = tv; return {}; }
            auto t = to_text(st.env, st.strings, tv); if (!t) return std::unexpected(t.error());
            Writer w(st.env);
            bool in_sp = true;
            for (char ch : *t) {
                if (ch == ' ') { if (!in_sp) { w << " "; in_sp = true; } }
                else { w << Text(&ch, 1); in_sp = false; }
            }
            Text trimmed = w.text();
            if (!trimmed.empty() && trimmed.back() == ' ') trimmed.remove_suffix(1);
            if (!w.good()) return budget;
            auto k = keep(st.strings, trimmed); if (!k) return std::unexpected(k.error());
            fv = FormulaValue::make_text(*k);
            return {};
        });
    }

    if (eq_ascii(fn_name, "VALUE")) {
        if (args.size() != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        return eval_broadcast_1(st, args[0], out, [&](const FormulaValue& v, FormulaValue& fv) noexcept -> Expected<void> {
            if (v.kind == FormulaValue::Kind::Error || v.kind == FormulaValue::Kind::Number) { fv = v; return {}; }
            if (v.kind == FormulaValue::Kind::Blank) { fv = FormulaValue::make_number(0.0); return {}; }
            if (v.kind == FormulaValue::Kind::Bool) { fv = FormulaValue::make_error("#VALUE!"); return {}; }
            double d = 0.0;
            fv = parse_value_text(v.text, d) ? FormulaValue::make_number(d) : FormulaValue::make_error("#VALUE!");
            return {};
        });
    }

    if (eq_ascii(fn_name, "EXACT")) {
        if (args.size() != 2) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        return eval_broadcast_2(st, args[0], args[1], out, [&](const FormulaValue& a, const FormulaValue& b, FormulaValue& fv) noexcept -> Expected<void> {
            if (a.kind == FormulaValue::Kind::Error) { fv = a; return {}; }
            if (b.kind == FormulaValue::Kind::Error) { fv = b; return {}; }
            auto ta = to_text(st.env, st.strings, a); if (!ta) return std::unexpected(ta.error());
            auto tb = to_text(st.env, st.strings, b); if (!tb) return std::unexpected(tb.error());
            fv = FormulaValue::make_bool(*ta == *tb);
            return {};
        });
    }

    if (eq_ascii(fn_name, "PROPER")) {
        if (args.size() != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v = scalar_of(args[0]);
        if (v.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v, out);
        auto t = to_text(st.env, st.strings, v); if (!t) return std::unexpected(t.error());
        Writer w(st.env);
        bool cap = true;
        for (char ch : *t) {
            if (is_ascii_alpha(ch)) {
                const char out_c = cap ? upper_ascii(ch) : lower_ascii(ch);
                w << Text(&out_c, 1);
                cap = false;
            } else {
                w << Text(&ch, 1);
                cap = true;
            }
        }
        if (!w.good()) return budget;
        auto k = keep(st.strings, w.text()); if (!k) return std::unexpected(k.error());
        return make_scalar(st.env, FormulaValue::make_text(*k), out);
    }

    if (eq_ascii(fn_name, "REPT")) {
        if (args.size() != 2) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue tv = scalar_of(args[0]), nv = scalar_of(args[1]);
        if (tv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, tv, out);
        if (nv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, nv, out);
        auto t = to_text(st.env, st.strings, tv); if (!t) return std::unexpected(t.error());
        bool ok = false;
        int64_t times = 0;
        if (!double_to_i64_in_range(to_number(nv, ok), 0, 32767, times) || !ok) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        if (uint64_t(times) * uint64_t(t->size()) > 32767u) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        Writer w(st.env);
        for (int64_t i = 0; i < times; ++i) w << *t;
        if (!w.good()) return budget;
        auto k = keep(st.strings, w.text()); if (!k) return std::unexpected(k.error());
        return make_scalar(st.env, FormulaValue::make_text(*k), out);
    }

    if (eq_ascii(fn_name, "REPLACE")) {
        if (args.size() != 4) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v0 = scalar_of(args[0]), v1 = scalar_of(args[1]), v2 = scalar_of(args[2]), v3 = scalar_of(args[3]);
        if (v0.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v0, out);
        if (v1.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v1, out);
        if (v2.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v2, out);
        if (v3.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v3, out);
        auto old_t = to_text(st.env, st.strings, v0); if (!old_t) return std::unexpected(old_t.error());
        auto new_t = to_text(st.env, st.strings, v3); if (!new_t) return std::unexpected(new_t.error());
        bool ok1 = false, ok2 = false;
        const double sd = to_number(v1, ok1), nd = to_number(v2, ok2);
        if (!ok1 || !ok2 || std::trunc(sd) < 1.0 || std::trunc(nd) < 0.0) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        const std::size_t s0 = static_cast<std::size_t>(std::trunc(sd)) - 1u;
        const std::size_t cnt = static_cast<std::size_t>(std::trunc(nd));
        std::size_t b0 = 0, cp = 0;
        while (cp < s0 && b0 < old_t->size()) { b0 = utf8_next(*old_t, b0); ++cp; }
        std::size_t b1 = b0, taken = 0;
        while (taken < cnt && b1 < old_t->size()) { b1 = utf8_next(*old_t, b1); ++taken; }
        Writer w(st.env);
        w << old_t->substr(0, b0) << *new_t << old_t->substr(b1);
        if (!w.good()) return budget;
        auto k = keep(st.strings, w.text()); if (!k) return std::unexpected(k.error());
        return make_scalar(st.env, FormulaValue::make_text(*k), out);
    }

    if (eq_ascii(fn_name, "TEXTJOIN")) {
        if (args.size() < 3) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue dv = scalar_of(args[0]), iv = scalar_of(args[1]);
        if (dv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, dv, out);
        if (iv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, iv, out);
        auto delim = to_text(st.env, st.strings, dv); if (!delim) return std::unexpected(delim.error());
        bool oki = false;
        const bool ignore_empty = to_bool(iv, oki);
        if (!oki) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        Writer w(st.env);
        bool first = true;
        for (std::size_t i = 2; i < args.size(); ++i) {
            for (std::size_t j = 0; j < args[i].cells.size(); ++j) {
                if (auto s = st.step(); !s) return s;
                const auto& cv = args[i].cells[j];
                if (cv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, cv, out);
                auto ct = to_text(st.env, st.strings, cv); if (!ct) return std::unexpected(ct.error());
                if (ignore_empty && ct->empty()) continue;
                if (!first) w << *delim;
                w << *ct;
                first = false;
            }
        }
        if (!w.good()) return budget;
        auto k = keep(st.strings, w.text()); if (!k) return std::unexpected(k.error());
        return make_scalar(st.env, FormulaValue::make_text(*k), out);
    }

    if (eq_ascii(fn_name, "TEXTBEFORE") || eq_ascii(fn_name, "TEXTAFTER")) {
        const bool is_before = eq_ascii(fn_name, "TEXTBEFORE");
        if (args.size() < 2 || args.size() > 6) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue tv = scalar_of(args[0]), dv = scalar_of(args[1]);
        if (tv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, tv, out);
        if (dv.kind == FormulaValue::Kind::Error) return make_scalar(st.env, dv, out);
        auto txt = to_text(st.env, st.strings, tv); if (!txt) return std::unexpected(txt.error());
        auto delim = to_text(st.env, st.strings, dv); if (!delim) return std::unexpected(delim.error());
        int64_t inst = 1, match_mode = 0;
        if (args.size() >= 3 && !args[2].omitted && scalar_of(args[2]).kind != FormulaValue::Kind::Blank) {
            bool ok = false;
            if (!double_to_i64_in_range(to_number(scalar_of(args[2]), ok), -32767, 32767, inst) || !ok || inst == 0) {
                return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
            }
        }
        if (args.size() >= 4 && !args[3].omitted && scalar_of(args[3]).kind != FormulaValue::Kind::Blank) {
            bool ok = false;
            if (!double_to_i64_in_range(to_number(scalar_of(args[3]), ok), 0, 1, match_mode) || !ok) {
                return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
            }
        }
        std::size_t pos = 0;
        if (!find_delim_instance(*txt, *delim, inst, match_mode == 1, pos)) {
            if (args.size() >= 6 && !args[5].omitted) return copy_array(args[5], out);
            return make_scalar(st.env, FormulaValue::make_error("#N/A"), out);
        }
        const Text slice = is_before ? txt->substr(0, pos) : txt->substr(pos + delim->size());
        auto k = keep(st.strings, slice); if (!k) return std::unexpected(k.error());
        return make_scalar(st.env, FormulaValue::make_text(*k), out);
    }

    // -------------------------------------------------------------------------
    // Date & Time
    // -------------------------------------------------------------------------
    if (eq_ascii(fn_name, "EDATE") || eq_ascii(fn_name, "EOMONTH")) {
        const bool eom = eq_ascii(fn_name, "EOMONTH");
        if (args.size() != 2) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v0 = scalar_of(args[0]), v1 = scalar_of(args[1]);
        if (v0.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v0, out);
        if (v1.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v1, out);
        bool ok0 = false, ok1 = false;
        const double s = to_number(v0, ok0);
        int64_t mos = 0;
        if (!ok0 || !double_to_i64_in_range(to_number(v1, ok1), -120000, 120000, mos) || !ok1) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        int32_t y = 0, m = 0, d = 0;
        if (!serial_to_ymd(s, st.ctx.is_date1904(), y, m, d)) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        const int64_t total_m = int64_t(y) * 12 + (m - 1) + mos;
        int64_t ny = total_m / 12, nm0 = total_m % 12;
        if (nm0 < 0) { nm0 += 12; --ny; }
        const int32_t nm = static_cast<int32_t>(nm0 + 1);
        const int dim = days_in_excel_month(ny, nm, st.ctx.is_date1904());
        const int32_t nd = eom ? dim : (std::min)(d, dim);
        double res = 0.0;
        if (!date_to_serial(static_cast<int32_t>(ny), nm, nd, st.ctx.is_date1904(), res)) {
            return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        }
        return make_scalar(st.env, FormulaValue::make_number(res), out);
    }

    if (eq_ascii(fn_name, "DAYS")) {
        if (args.size() != 2) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue ve = scalar_of(args[0]), vs = scalar_of(args[1]);
        if (ve.kind == FormulaValue::Kind::Error) return make_scalar(st.env, ve, out);
        if (vs.kind == FormulaValue::Kind::Error) return make_scalar(st.env, vs, out);
        bool oke = false, oks = false;
        const double de = to_number(ve, oke), ds = to_number(vs, oks);
        if (!oke || !oks) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        return make_scalar(st.env, FormulaValue::make_number(std::floor(de) - std::floor(ds)), out);
    }

    if (eq_ascii(fn_name, "DATEDIF")) {
        if (args.size() != 3) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue vs = scalar_of(args[0]), ve = scalar_of(args[1]), vu = scalar_of(args[2]);
        if (vs.kind == FormulaValue::Kind::Error) return make_scalar(st.env, vs, out);
        if (ve.kind == FormulaValue::Kind::Error) return make_scalar(st.env, ve, out);
        if (vu.kind == FormulaValue::Kind::Error) return make_scalar(st.env, vu, out);
        bool oks = false, oke = false;
        const double ds = std::floor(to_number(vs, oks)), de = std::floor(to_number(ve, oke));
        if (!oks || !oke) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        if (ds > de) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        int32_t y1 = 0, m1 = 0, d1 = 0, y2 = 0, m2 = 0, d2 = 0;
        if (!serial_to_ymd(ds, st.ctx.is_date1904(), y1, m1, d1) ||
            !serial_to_ymd(de, st.ctx.is_date1904(), y2, m2, d2)) {
            return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        }
        auto unit = to_text(st.env, st.strings, vu); if (!unit) return std::unexpected(unit.error());
        if (eq_ascii(*unit, "D")) return make_scalar(st.env, FormulaValue::make_number(de - ds), out);
        int64_t years = int64_t(y2) - int64_t(y1);
        int64_t months = years * 12 + (int64_t(m2) - int64_t(m1));
        if (d2 < d1) --months;
        if (m2 < m1 || (m2 == m1 && d2 < d1)) --years;
        if (eq_ascii(*unit, "Y")) return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(years)), out);
        if (eq_ascii(*unit, "M")) return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(months)), out);
        if (eq_ascii(*unit, "YM")) return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(months - years * 12)), out);
        if (eq_ascii(*unit, "YD")) {
            double anniv = 0.0;
            if (!date_to_serial(y1 + static_cast<int32_t>(years), m1, d1, st.ctx.is_date1904(), anniv)) {
                return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
            }
            return make_scalar(st.env, FormulaValue::make_number(de - anniv), out);
        }
        if (eq_ascii(*unit, "MD")) {
            if (d2 >= d1) return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(d2 - d1)), out);
            int32_t pm = m2 - 1, py = y2;
            if (pm < 1) { pm = 12; --py; }
            const int dim = days_in_excel_month(py, pm, st.ctx.is_date1904());
            return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(dim - d1 + d2)), out);
        }
        return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
    }

    if (eq_ascii(fn_name, "NETWORKDAYS")) {
        if (args.size() < 2 || args.size() > 3) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        bool oks = false, oke = false;
        const double ds = to_number(scalar_of(args[0]), oks), de = to_number(scalar_of(args[1]), oke);
        if (!oks || !oke || !std::isfinite(ds) || !std::isfinite(de)) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        int64_t s = static_cast<int64_t>(std::floor(ds)), e = static_cast<int64_t>(std::floor(de));
        const bool neg = s > e;
        if (neg) std::swap(s, e);
        const FormulaArrayValue* hols = (args.size() == 3 && !args[2].omitted) ? &args[2] : nullptr;
        int64_t cnt = 0;
        for (int64_t d = s; d <= e; ++d) {
            if (auto r = st.step(); !r) return r;
            if (is_business_day(d, st.ctx.is_date1904(), hols)) ++cnt;
        }
        return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(neg ? -cnt : cnt)), out);
    }

    if (eq_ascii(fn_name, "WORKDAY")) {
        if (args.size() < 2 || args.size() > 3) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        bool oks = false, okd = false;
        const double ds = to_number(scalar_of(args[0]), oks);
        int64_t delta = 0;
        if (!oks || !double_to_i64_in_range(to_number(scalar_of(args[1]), okd), -100000, 100000, delta) || !okd) {
            return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        }
        int64_t cur = static_cast<int64_t>(std::floor(ds));
        const int64_t dir = (delta >= 0) ? 1 : -1;
        int64_t rem = (delta >= 0) ? delta : -delta;
        const FormulaArrayValue* hols = (args.size() == 3 && !args[2].omitted) ? &args[2] : nullptr;
        while (rem > 0) {
            if (auto r = st.step(); !r) return r;
            cur += dir;
            if (is_business_day(cur, st.ctx.is_date1904(), hols)) --rem;
        }
        return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(cur)), out);
    }

    if (eq_ascii(fn_name, "TIME")) {
        if (args.size() != 3) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        bool okh = false, okm = false, oks = false;
        const double h = to_number(scalar_of(args[0]), okh);
        const double m = to_number(scalar_of(args[1]), okm);
        const double s = to_number(scalar_of(args[2]), oks);
        if (!okh || !okm || !oks) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const double total_s = std::trunc(h) * 3600.0 + std::trunc(m) * 60.0 + std::trunc(s);
        if (total_s < 0.0 || !std::isfinite(total_s)) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        const double frac = std::fmod(total_s, 86400.0) / 86400.0;
        return make_scalar(st.env, FormulaValue::make_number(frac), out);
    }

    if (eq_ascii(fn_name, "HOUR") || eq_ascii(fn_name, "MINUTE") || eq_ascii(fn_name, "SECOND")) {
        if (args.size() != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v = scalar_of(args[0]);
        if (v.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v, out);
        bool ok = false;
        const double serial = to_number(v, ok);
        if (!ok || !std::isfinite(serial) || serial < 0.0) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        long long secs = std::llround((serial - std::floor(serial)) * 86400.0) % 86400;
        int val = eq_ascii(fn_name, "HOUR") ? static_cast<int>(secs / 3600)
                : eq_ascii(fn_name, "MINUTE") ? static_cast<int>((secs % 3600) / 60)
                                              : static_cast<int>(secs % 60);
        return make_scalar(st.env, FormulaValue::make_number(static_cast<double>(val)), out);
    }

    if (eq_ascii(fn_name, "TODAY") || eq_ascii(fn_name, "NOW")) {
        if (args.size() != 0) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        std::tm utc{};
        if (!get_utc_now_tm(utc)) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        double serial = 0.0;
        if (!date_to_serial(utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, st.ctx.is_date1904(), serial)) {
            return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        }
        if (eq_ascii(fn_name, "NOW")) {
            serial += (utc.tm_hour * 3600.0 + utc.tm_min * 60.0 + utc.tm_sec) / 86400.0;
        }
        return make_scalar(st.env, FormulaValue::make_number(serial), out);
    }

    // -------------------------------------------------------------------------
    // Information
    // -------------------------------------------------------------------------
    if (eq_ascii(fn_name, "ISTEXT") || eq_ascii(fn_name, "ISLOGICAL") ||
        eq_ascii(fn_name, "ISERR") || eq_ascii(fn_name, "ISNA")) {
        if (args.size() != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const bool is_txt = eq_ascii(fn_name, "ISTEXT");
        const bool is_log = eq_ascii(fn_name, "ISLOGICAL");
        const bool is_err = eq_ascii(fn_name, "ISERR");
        return eval_broadcast_1(st, args[0], out, [&](const FormulaValue& v, FormulaValue& fv) noexcept -> Expected<void> {
            bool res = false;
            if (is_txt) res = (v.kind == FormulaValue::Kind::Text);
            else if (is_log) res = (v.kind == FormulaValue::Kind::Bool);
            else if (is_err) res = (v.kind == FormulaValue::Kind::Error && !eq_ascii(v.text, "#N/A"));
            else res = (v.kind == FormulaValue::Kind::Error && eq_ascii(v.text, "#N/A"));
            fv = FormulaValue::make_bool(res);
            return {};
        });
    }

    if (eq_ascii(fn_name, "NA")) {
        if (args.size() != 0) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        return make_scalar(st.env, FormulaValue::make_error("#N/A"), out);
    }

    if (eq_ascii(fn_name, "TYPE")) {
        if (args.size() != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        if (args[0].rows > 1 || args[0].cols > 1) return make_scalar(st.env, FormulaValue::make_number(64.0), out);
        const auto v = scalar_of(args[0]);
        double code = 1.0;
        if (v.kind == FormulaValue::Kind::Text) code = 2.0;
        else if (v.kind == FormulaValue::Kind::Bool) code = 4.0;
        else if (v.kind == FormulaValue::Kind::Error) code = 16.0;
        return make_scalar(st.env, FormulaValue::make_number(code), out);
    }

    if (eq_ascii(fn_name, "N")) {
        if (args.size() != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const auto v = scalar_of(args[0]);
        if (v.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v, out);
        if (v.kind == FormulaValue::Kind::Number) return make_scalar(st.env, v, out);
        if (v.kind == FormulaValue::Kind::Bool) return make_scalar(st.env, FormulaValue::make_number(v.boolean ? 1.0 : 0.0), out);
        return make_scalar(st.env, FormulaValue::make_number(0.0), out);
    }

    if (eq_ascii(fn_name, "T")) {
        if (args.size() != 1) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const auto v = scalar_of(args[0]);
        if (v.kind == FormulaValue::Kind::Error || v.kind == FormulaValue::Kind::Text) return make_scalar(st.env, v, out);
        return make_scalar(st.env, FormulaValue::make_text({}), out);
    }

    // -------------------------------------------------------------------------
    // Financial
    // -------------------------------------------------------------------------
    if (eq_ascii(fn_name, "PMT") || eq_ascii(fn_name, "PV") || eq_ascii(fn_name, "FV")) {
        if (args.size() < 3 || args.size() > 5) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        bool ok0 = false, ok1 = false, ok2 = false, ok3 = true, ok4 = true;
        const double rate = to_number(scalar_of(args[0]), ok0);
        const double nper = to_number(scalar_of(args[1]), ok1);
        const double arg2 = to_number(scalar_of(args[2]), ok2);
        double arg3 = 0.0, type = 0.0;
        if (args.size() >= 4 && !args[3].omitted) arg3 = to_number(scalar_of(args[3]), ok3);
        if (args.size() >= 5 && !args[4].omitted) type = to_number(scalar_of(args[4]), ok4);
        if (!ok0 || !ok1 || !ok2 || !ok3 || !ok4) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const double t_fac = (type != 0.0) ? (1.0 + rate) : 1.0;
        double res = 0.0;
        if (eq_ascii(fn_name, "PMT")) {
            if (nper == 0.0) return make_scalar(st.env, FormulaValue::make_error("#DIV/0!"), out);
            if (rate == 0.0) res = -(arg2 + arg3) / nper;
            else {
                const double pvif = std::pow(1.0 + rate, nper);
                res = -(rate * (arg2 * pvif + arg3)) / (t_fac * (pvif - 1.0));
            }
        } else if (eq_ascii(fn_name, "PV")) {
            if (rate == 0.0) res = -(arg2 * nper + arg3);
            else {
                const double pvif = std::pow(1.0 + rate, nper);
                res = -(arg2 * t_fac * (pvif - 1.0) / rate + arg3) / pvif;
            }
        } else {
            if (rate == 0.0) res = -(arg3 + arg2 * nper);
            else {
                const double pvif = std::pow(1.0 + rate, nper);
                res = -(arg3 * pvif + arg2 * t_fac * (pvif - 1.0) / rate);
            }
        }
        bool finite = false;
        const double canon = canonicalize_sheet_number(res, finite);
        return make_scalar(st.env, finite ? FormulaValue::make_number(canon) : FormulaValue::make_error("#NUM!"), out);
    }

    if (eq_ascii(fn_name, "IRR")) {
        if (args.size() < 1 || args.size() > 2) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
        const auto& va = args[0];
        const std::size_t n = va.cells.size();
        if (n < 2) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        Vec<double> cfs(st.env.memory, Budget::staging);
        if (auto r = cfs.reserve(n); !r) return std::unexpected(r.error());
        bool has_pos = false, has_neg = false;
        for (std::size_t i = 0; i < n; ++i) {
            const auto& v = va.cells[i];
            if (v.kind == FormulaValue::Kind::Error) return make_scalar(st.env, v, out);
            if (v.kind != FormulaValue::Kind::Number) continue;
            if (!std::isfinite(v.number)) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
            if (v.number > 0.0) has_pos = true;
            if (v.number < 0.0) has_neg = true;
            if (!cfs.push(v.number)) return budget;
        }
        if (cfs.size() < 2 || !has_pos || !has_neg) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        double guess = 0.1;
        if (args.size() == 2 && !args[1].omitted && scalar_of(args[1]).kind != FormulaValue::Kind::Blank) {
            bool okg = false;
            guess = to_number(scalar_of(args[1]), okg);
            if (!okg) return make_scalar(st.env, FormulaValue::make_error("#VALUE!"), out);
            if (!std::isfinite(guess) || guess <= -1.0) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        }
        auto eval_f = [&](double r, double& f, double& df) noexcept -> bool {
            const double op = 1.0 + r;
            if (op <= 0.0 || !std::isfinite(op)) return false;
            f = 0.0; df = 0.0;
            for (std::size_t i = 0; i < cfs.size(); ++i) {
                const double t = static_cast<double>(i);
                const double disc = std::pow(op, -t);
                if (!std::isfinite(disc)) return false;
                f += cfs[i] * disc;
                df += -t * cfs[i] * disc / op;
            }
            return std::isfinite(f) && std::isfinite(df);
        };
        bool converged = false;
        double rate = guess;
        for (int iter = 0; iter < 100; ++iter) {
            if (auto s = st.step(); !s) return s;
            double f = 0.0, df = 0.0;
            if (!eval_f(rate, f, df)) break;
            if (std::fabs(f) < 1e-10) { converged = true; break; }
            if (std::fabs(df) < 1e-15) break;
            double next = rate - f / df;
            if (next <= -1.0) next = (rate - 1.0) * 0.5;
            double nf = 0.0, ndf = 0.0;
            for (int ls = 0; ls < 12; ++ls) {
                if (eval_f(next, nf, ndf) && std::fabs(nf) <= std::fabs(f) * 1.05) break;
                next = 0.5 * (rate + next);
            }
            if (std::fabs(next - rate) < 1e-11 && std::fabs(nf) < 1e-7) { rate = next; converged = true; break; }
            rate = next;
        }
        if (!converged) {
            static constexpr double kGrid[] = {-0.999, -0.9, -0.5, -0.1, 0.0, 0.1, 0.5, 1.0, 2.0, 5.0, 10.0, 50.0};
            for (std::size_t g = 0; g + 1 < sizeof(kGrid) / sizeof(kGrid[0]) && !converged; ++g) {
                double lo = kGrid[g], hi = kGrid[g + 1], flo = 0.0, dflo = 0.0, fhi = 0.0, dfhi = 0.0;
                if (!eval_f(lo, flo, dflo) || !eval_f(hi, fhi, dfhi)) continue;
                if ((flo < 0.0 && fhi > 0.0) || (flo > 0.0 && fhi < 0.0)) {
                    for (int bi = 0; bi < 100; ++bi) {
                        if (auto s = st.step(); !s) return s;
                        const double mid = 0.5 * (lo + hi);
                        double fm = 0.0, dfm = 0.0;
                        if (!eval_f(mid, fm, dfm)) break;
                        if (std::fabs(fm) < 1e-10 || (hi - lo) < 1e-12) { rate = mid; converged = true; break; }
                        if ((flo < 0.0 && fm < 0.0) || (flo > 0.0 && fm > 0.0)) { lo = mid; flo = fm; }
                        else { hi = mid; fhi = fm; }
                    }
                }
            }
        }
        if (!converged) return make_scalar(st.env, FormulaValue::make_error("#NUM!"), out);
        bool finite = false;
        const double canon = canonicalize_sheet_number(rate, finite);
        return make_scalar(st.env, finite ? FormulaValue::make_number(canon) : FormulaValue::make_error("#NUM!"), out);
    }

    handled = false;
    return {};
}

} // namespace ox::sheet::detail
