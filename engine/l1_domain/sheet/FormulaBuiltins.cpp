/**
 * @file FormulaBuiltins.cpp
 * @brief Built-in arithmetic, logical, array, lookup and financial functions.
 */

#include "FormulaParser.hpp"

#include <cstdio>
#include <cstring>

namespace ox::sheet::formula {

Text utf8_left_slice(Text s, std::size_t n) noexcept {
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

Text utf8_right_slice(Text s, std::size_t n) noexcept {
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

auto FormulaParser::eval_function(Text fn_name, Vec<FormulaArrayValue>& args, FormulaArrayValue& out) noexcept -> Expected<void> {
    if (fn_name.size() > 12 && eq_ascii(fn_name.substr(0, 12), "_xlfn._xlws.")) {
        fn_name.remove_prefix(12);
    } else if (fn_name.size() > 6 && eq_ascii(fn_name.substr(0, 6), "_xlfn.")) {
        fn_name.remove_prefix(6);
    }
    if (eq_ascii(fn_name, "SUM")) {
        double total = 0.0;
        for (std::size_t i = 0; i < args.size(); ++i) {
            for (std::size_t j = 0; j < args[i].cells.size(); ++j) {
                const auto& v = args[i].cells[j];
                if (v.kind == FormulaValue::Kind::Error) return make_scalar(env, v, out);
                if (v.kind == FormulaValue::Kind::Number) total += v.number;
                else if (v.kind == FormulaValue::Kind::Bool && args[i].is_scalar()) total += v.boolean ? 1.0 : 0.0;
            }
        }
        bool finite = false;
        const double res = canonicalize_sheet_number(total, finite);
        return make_scalar(env, finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!"), out);
    }
    if (eq_ascii(fn_name, "AVERAGE")) {
        double total = 0.0;
        uint64_t cnt = 0;
        for (std::size_t i = 0; i < args.size(); ++i) {
            for (std::size_t j = 0; j < args[i].cells.size(); ++j) {
                const auto& v = args[i].cells[j];
                if (v.kind == FormulaValue::Kind::Error) return make_scalar(env, v, out);
                if (v.kind == FormulaValue::Kind::Number) { total += v.number; ++cnt; }
            }
        }
        if (cnt == 0) return make_scalar(env, FormulaValue::make_error("#DIV/0!"), out);
        bool finite = false;
        const double res = canonicalize_sheet_number(total / static_cast<double>(cnt), finite);
        return make_scalar(env, finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!"), out);
    }
    if (eq_ascii(fn_name, "MIN") || eq_ascii(fn_name, "MAX")) {
        const bool is_min = eq_ascii(fn_name, "MIN");
        bool found = false;
        double best = 0.0;
        for (std::size_t i = 0; i < args.size(); ++i) {
            for (std::size_t j = 0; j < args[i].cells.size(); ++j) {
                const auto& v = args[i].cells[j];
                if (v.kind == FormulaValue::Kind::Error) return make_scalar(env, v, out);
                if (v.kind == FormulaValue::Kind::Number) {
                    if (!found || (is_min ? (v.number < best) : (v.number > best))) { best = v.number; found = true; }
                }
            }
        }
        return make_scalar(env, FormulaValue::make_number(found ? best : 0.0), out);
    }
    if (eq_ascii(fn_name, "COUNT") || eq_ascii(fn_name, "COUNTA")) {
        const bool count_all = eq_ascii(fn_name, "COUNTA");
        uint64_t cnt = 0;
        for (std::size_t i = 0; i < args.size(); ++i) {
            for (std::size_t j = 0; j < args[i].cells.size(); ++j) {
                const auto& v = args[i].cells[j];
                if (count_all ? (v.kind != FormulaValue::Kind::Blank) : (v.kind == FormulaValue::Kind::Number)) ++cnt;
            }
        }
        return make_scalar(env, FormulaValue::make_number(static_cast<double>(cnt)), out);
    }
    if (eq_ascii(fn_name, "PRODUCT")) {
        double prod = 1.0;
        bool any = false;
        for (std::size_t i = 0; i < args.size(); ++i) {
            for (std::size_t j = 0; j < args[i].cells.size(); ++j) {
                const auto& v = args[i].cells[j];
                if (v.kind == FormulaValue::Kind::Error) return make_scalar(env, v, out);
                if (v.kind == FormulaValue::Kind::Number) { prod *= v.number; any = true; }
            }
        }
        bool finite = false;
        const double res = canonicalize_sheet_number(any ? prod : 0.0, finite);
        return make_scalar(env, finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!"), out);
    }
    if (eq_ascii(fn_name, "IF")) {
        if (args.size() < 2 || args.size() > 3) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const auto& cond_arr = args[0];
        if (cond_arr.is_scalar()) {
            const FormulaValue cond = scalar_of(cond_arr);
            if (cond.kind == FormulaValue::Kind::Error) return make_scalar(env, cond, out, cond_arr.unknown_function);
            bool ok = false;
            const bool b = to_bool(cond, ok);
            if (!ok) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out, cond_arr.unknown_function);
            if (b) return copy_array(args[1], out, cond_arr.unknown_function);
            if (args.size() == 3) return copy_array(args[2], out, cond_arr.unknown_function);
            return make_scalar(env, FormulaValue::make_bool(false), out, cond_arr.unknown_function);
        }
        uint32_t out_r = (std::max)(cond_arr.rows, args[1].rows);
        uint32_t out_c = (std::max)(cond_arr.cols, args[1].cols);
        if (args.size() == 3) {
            out_r = (std::max)(out_r, args[2].rows);
            out_c = (std::max)(out_c, args[2].cols);
        }
        if (uint64_t(out_r) * uint64_t(out_c) > 65536u) return std::unexpected(InternalError::SecurityLimit);
        out.cells.clear();
        out.rows = out_r;
        out.cols = out_c;
        out.unknown_function = cond_arr.unknown_function;
        out.omitted = false;
        if (auto res = out.cells.reserve(size_t(out_r) * size_t(out_c)); !res) return std::unexpected(res.error());
        for (uint32_t r = 0; r < out_r; ++r) {
            for (uint32_t c = 0; c < out_c; ++c) {
                if (auto st = step(); !st) return st;
                const bool ok0 = (cond_arr.rows == 1 || r < cond_arr.rows) && (cond_arr.cols == 1 || c < cond_arr.cols);
                FormulaValue fv{};
                if (!ok0) fv = FormulaValue::make_error("#N/A");
                else {
                    const auto& cv = cond_arr.cells[size_t(cond_arr.rows == 1 ? 0u : r) * cond_arr.cols + (cond_arr.cols == 1 ? 0u : c)];
                    if (cv.kind == FormulaValue::Kind::Error) fv = cv;
                    else {
                        bool okb = false;
                        const bool b = to_bool(cv, okb);
                        if (!okb) fv = FormulaValue::make_error("#VALUE!");
                        else {
                            const FormulaArrayValue* branch = b ? &args[1] : (args.size() == 3 ? &args[2] : nullptr);
                            if (!branch) fv = FormulaValue::make_bool(false);
                            else {
                                const bool okbr = (branch->rows == 1 || r < branch->rows) && (branch->cols == 1 || c < branch->cols);
                                if (!okbr) fv = FormulaValue::make_error("#N/A");
                                else fv = branch->cells[size_t(branch->rows == 1 ? 0u : r) * branch->cols + (branch->cols == 1 ? 0u : c)];
                            }
                        }
                    }
                }
                if (auto pu = out.cells.push(fv); !pu) return std::unexpected(pu.error());
            }
        }
        return {};
    }
    if (eq_ascii(fn_name, "IFERROR")) {
        if (args.size() != 2) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        if (args[0].unknown_function) return make_scalar(env, scalar_of(args[0]), out, true);
        const FormulaValue v = scalar_of(args[0]);
        if (v.kind == FormulaValue::Kind::Error) return copy_array(args[1], out, false);
        return copy_array(args[0], out, false);
    }
    if (eq_ascii(fn_name, "AND") || eq_ascii(fn_name, "OR")) {
        const bool is_and = eq_ascii(fn_name, "AND");
        bool res = is_and;
        for (std::size_t i = 0; i < args.size(); ++i) {
            for (std::size_t j = 0; j < args[i].cells.size(); ++j) {
                const auto& v = args[i].cells[j];
                if (v.kind == FormulaValue::Kind::Error) return make_scalar(env, v, out);
                if (v.kind == FormulaValue::Kind::Blank) continue;
                bool ok = false;
                const bool b = to_bool(v, ok);
                if (!ok) continue;
                res = is_and ? (res && b) : (res || b);
            }
        }
        return make_scalar(env, FormulaValue::make_bool(res), out);
    }
    if (eq_ascii(fn_name, "NOT")) {
        if (args.size() != 1) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        bool ok = false;
        const bool b = to_bool(scalar_of(args[0]), ok);
        if (!ok) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        return make_scalar(env, FormulaValue::make_bool(!b), out);
    }
    if (eq_ascii(fn_name, "ABS") || eq_ascii(fn_name, "INT") || eq_ascii(fn_name, "SQRT")) {
        if (args.size() != 1) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v = scalar_of(args[0]);
        if (v.kind == FormulaValue::Kind::Error) return make_scalar(env, v, out);
        bool ok = false;
        const double d = to_number(v, ok);
        if (!ok) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        if (eq_ascii(fn_name, "SQRT")) {
            if (d < 0.0) return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
            bool finite = false;
            const double res = canonicalize_sheet_number(std::sqrt(d), finite);
            return make_scalar(env, finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!"), out);
        }
        if (eq_ascii(fn_name, "ABS")) {
            bool finite = false;
            const double res = canonicalize_sheet_number(std::fabs(d), finite);
            return make_scalar(env, finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!"), out);
        }
        bool finite = false;
        const double res = canonicalize_sheet_number(std::floor(d), finite);
        return make_scalar(env, finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!"), out);
    }
    if (eq_ascii(fn_name, "ROUND") || eq_ascii(fn_name, "MOD") || eq_ascii(fn_name, "POWER")) {
        if (args.size() != 2) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v0 = scalar_of(args[0]), v1 = scalar_of(args[1]);
        if (v0.kind == FormulaValue::Kind::Error) return make_scalar(env, v0, out);
        if (v1.kind == FormulaValue::Kind::Error) return make_scalar(env, v1, out);
        bool ok1 = false, ok2 = false;
        const double a = to_number(v0, ok1), b = to_number(v1, ok2);
        if (!ok1 || !ok2) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        if (eq_ascii(fn_name, "ROUND")) {
            double rounded = 0.0;
            if (!excel_round_half_away(a, b, rounded)) return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
            return make_scalar(env, FormulaValue::make_number(rounded), out);
        }
        if (eq_ascii(fn_name, "MOD")) {
            if (b == 0.0) return make_scalar(env, FormulaValue::make_error("#DIV/0!"), out);
            double rem = 0.0;
            if (!excel_mod(a, b, rem)) return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
            return make_scalar(env, FormulaValue::make_number(rem), out);
        }
        if (a == 0.0 && b < 0.0) return make_scalar(env, FormulaValue::make_error("#DIV/0!"), out);
        bool finite = false;
        const double res = canonicalize_sheet_number(std::pow(a, b), finite);
        return make_scalar(env, finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!"), out);
    }
    if (eq_ascii(fn_name, "DATE")) {
        if (args.size() != 3) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue vy = scalar_of(args[0]), vm = scalar_of(args[1]), vd = scalar_of(args[2]);
        if (vy.kind == FormulaValue::Kind::Error) return make_scalar(env, vy, out);
        if (vm.kind == FormulaValue::Kind::Error) return make_scalar(env, vm, out);
        if (vd.kind == FormulaValue::Kind::Error) return make_scalar(env, vd, out);
        bool oky = false, okm = false, okd = false;
        const double dy = to_number(vy, oky), dm = to_number(vm, okm), dd = to_number(vd, okd);
        if (!oky || !okm || !okd) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        if (!std::isfinite(dy) || !std::isfinite(dm) || !std::isfinite(dd)) {
            return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
        }
        const double ty = std::trunc(dy), tm = std::trunc(dm), td = std::trunc(dd);
        if (ty < -1e7 || ty > 1e7 || tm < -1e7 || tm > 1e7 || td < -1e7 || td > 1e7) {
            return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
        }
        double serial = 0.0;
        if (!date_to_serial(static_cast<int32_t>(ty), static_cast<int32_t>(tm),
                            static_cast<int32_t>(td), ctx.is_date1904(), serial)) {
            return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
        }
        return make_scalar(env, FormulaValue::make_number(serial), out);
    }
    if (eq_ascii(fn_name, "YEAR") || eq_ascii(fn_name, "MONTH") || eq_ascii(fn_name, "DAY")) {
        if (args.size() != 1) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v = scalar_of(args[0]);
        if (v.kind == FormulaValue::Kind::Error) return make_scalar(env, v, out);
        bool ok = false;
        const double serial = to_number(v, ok);
        if (!ok) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        int32_t y = 0, m = 0, d = 0;
        if (!serial_to_ymd(serial, ctx.is_date1904(), y, m, d)) {
            return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
        }
        const int32_t part = eq_ascii(fn_name, "YEAR") ? y : (eq_ascii(fn_name, "MONTH") ? m : d);
        return make_scalar(env, FormulaValue::make_number(static_cast<double>(part)), out);
    }
    if (eq_ascii(fn_name, "WEEKDAY")) {
        if (args.size() < 1 || args.size() > 2) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v0 = scalar_of(args[0]);
        if (v0.kind == FormulaValue::Kind::Error) return make_scalar(env, v0, out);
        bool ok0 = false;
        const double serial = to_number(v0, ok0);
        if (!ok0) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        int32_t ret_type = 1;
        if (args.size() == 2) {
            const FormulaValue v1 = scalar_of(args[1]);
            if (v1.kind == FormulaValue::Kind::Error) return make_scalar(env, v1, out);
            bool ok1 = false;
            const double dt = to_number(v1, ok1);
            if (!ok1) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            int64_t rt = 0;
            if (!double_to_i64_in_range(dt, 1, 17, rt)) {
                return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
            }
            ret_type = static_cast<int32_t>(rt);
        }
        int32_t wd = 0;
        if (!serial_to_weekday(serial, ctx.is_date1904(), ret_type, wd)) {
            return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
        }
        return make_scalar(env, FormulaValue::make_number(static_cast<double>(wd)), out);
    }
    if (eq_ascii(fn_name, "ISBLANK") || eq_ascii(fn_name, "ISERROR") || eq_ascii(fn_name, "ISNUMBER")) {
        if (args.size() != 1) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const bool is_bl = eq_ascii(fn_name, "ISBLANK");
        const bool is_er = eq_ascii(fn_name, "ISERROR");
        const auto& arr = args[0];
        auto test_one = [&](const FormulaValue& v) noexcept -> bool {
            if (is_bl) return v.kind == FormulaValue::Kind::Blank;
            if (is_er) return v.kind == FormulaValue::Kind::Error;
            return v.kind == FormulaValue::Kind::Number;
        };
        if (arr.is_scalar()) {
            return make_scalar(env, FormulaValue::make_bool(test_one(scalar_of(arr))), out, arr.unknown_function);
        }
        out.cells.clear();
        out.rows = arr.rows;
        out.cols = arr.cols;
        out.unknown_function = arr.unknown_function;
        out.omitted = false;
        if (auto res = out.cells.reserve(arr.cells.size()); !res) return std::unexpected(res.error());
        for (std::size_t i = 0; i < arr.cells.size(); ++i) {
            if (auto p = out.cells.push(FormulaValue::make_bool(test_one(arr.cells[i]))); !p) {
                return std::unexpected(p.error());
            }
        }
        return {};
    }
    if (eq_ascii(fn_name, "LEN")) {
        if (args.size() != 1) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v0 = scalar_of(args[0]);
        if (v0.kind == FormulaValue::Kind::Error) return make_scalar(env, v0, out);
        auto t = to_text(v0);
        if (!t) return std::unexpected(t.error());
        return make_scalar(env, FormulaValue::make_number(static_cast<double>(utf8_codepoint_len(*t))), out);
    }
    if (eq_ascii(fn_name, "CONCAT") || eq_ascii(fn_name, "CONCATENATE")) {
        Writer w(env);
        for (std::size_t i = 0; i < args.size(); ++i) {
            for (std::size_t j = 0; j < args[i].cells.size(); ++j) {
                const auto& v = args[i].cells[j];
                if (v.kind == FormulaValue::Kind::Error) return make_scalar(env, v, out);
                auto t = to_text(v);
                if (!t) return std::unexpected(t.error());
                w << *t;
            }
        }
        if (!w.good()) return budget;
        auto joined = keep(strings, w.text());
        if (!joined) return std::unexpected(joined.error());
        return make_scalar(env, FormulaValue::make_text(*joined), out);
    }
    if (eq_ascii(fn_name, "UPPER") || eq_ascii(fn_name, "LOWER")) {
        if (args.size() != 1) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const bool up = eq_ascii(fn_name, "UPPER");
        auto t = to_text(scalar_of(args[0]));
        if (!t) return std::unexpected(t.error());
        Writer w(env);
        for (char c : *t) {
            if (up && c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            else if (!up && c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            w << Text(&c, 1);
        }
        if (!w.good()) return budget;
        auto s = keep(strings, w.text());
        if (!s) return std::unexpected(s.error());
        return make_scalar(env, FormulaValue::make_text(*s), out);
    }
    if (eq_ascii(fn_name, "LEFT") || eq_ascii(fn_name, "RIGHT")) {
        if (args.size() < 1 || args.size() > 2) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v0 = scalar_of(args[0]);
        if (v0.kind == FormulaValue::Kind::Error) return make_scalar(env, v0, out);
        auto t = to_text(v0);
        if (!t) return std::unexpected(t.error());
        const std::size_t cp_len = utf8_codepoint_len(*t);
        std::size_t take = (std::min)(cp_len, static_cast<std::size_t>(1));
        if (args.size() == 2) {
            const FormulaValue v1 = scalar_of(args[1]);
            if (v1.kind == FormulaValue::Kind::Error) return make_scalar(env, v1, out);
            bool ok = false;
            const double nd = to_number(v1, ok);
            if (!ok || !std::isfinite(nd)) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            const double nt = std::trunc(nd);
            if (nt < 0.0) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            take = (nt >= static_cast<double>(cp_len)) ? cp_len : static_cast<std::size_t>(nt);
        }
        const Text sub = eq_ascii(fn_name, "LEFT") ? utf8_left_slice(*t, take) : utf8_right_slice(*t, take);
        auto s = keep(strings, sub);
        if (!s) return std::unexpected(s.error());
        return make_scalar(env, FormulaValue::make_text(*s), out);
    }
    if (eq_ascii(fn_name, "INDEX")) {
        if (args.size() < 2 || args.size() > 3) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const auto& arr = args[0];
        const FormulaValue vr = scalar_of(args[1]);
        if (vr.kind == FormulaValue::Kind::Error) return make_scalar(env, vr, out);
        bool okr = false, okc = true;
        const double dr = to_number(vr, okr);
        double dc = 1.0;
        if (args.size() == 3) {
            const FormulaValue vc = scalar_of(args[2]);
            if (vc.kind == FormulaValue::Kind::Error) return make_scalar(env, vc, out);
            dc = to_number(vc, okc);
        }
        int64_t r = 0, c = 0;
        if (!okr || !okc ||
            !double_to_i64_in_range(dr, 1, static_cast<int64_t>(arr.rows), r) ||
            !double_to_i64_in_range(dc, 1, static_cast<int64_t>(arr.cols), c)) {
            return make_scalar(env, FormulaValue::make_error("#REF!"), out);
        }
        return make_scalar(env, arr.cells[size_t(r - 1) * arr.cols + size_t(c - 1)], out);
    }
    if (eq_ascii(fn_name, "SEQUENCE")) {
        if (args.size() < 1 || args.size() > 4) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue vr = scalar_of(args[0]);
        if (vr.kind == FormulaValue::Kind::Error) return make_scalar(env, vr, out);
        bool ok = false;
        const double dr = to_number(vr, ok);
        int64_t r = 0;
        if (!ok || !double_to_i64_in_range(dr, 1, 10000, r)) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        int64_t c = 1;
        double start_v = 1.0, step_v = 1.0;
        if (args.size() >= 2 && scalar_of(args[1]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue vc = scalar_of(args[1]);
            if (vc.kind == FormulaValue::Kind::Error) return make_scalar(env, vc, out);
            const double dc = to_number(vc, ok);
            if (!ok || !double_to_i64_in_range(dc, 1, 1000, c)) {
                return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            }
        }
        if (args.size() >= 3 && scalar_of(args[2]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue vs = scalar_of(args[2]);
            if (vs.kind == FormulaValue::Kind::Error) return make_scalar(env, vs, out);
            start_v = to_number(vs, ok);
            if (!ok) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            if (!std::isfinite(start_v)) return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
        }
        if (args.size() >= 4 && scalar_of(args[3]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue vst = scalar_of(args[3]);
            if (vst.kind == FormulaValue::Kind::Error) return make_scalar(env, vst, out);
            step_v = to_number(vst, ok);
            if (!ok) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            if (!std::isfinite(step_v)) return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
        }
        if (uint64_t(r) * uint64_t(c) > 65536u) return std::unexpected(InternalError::SecurityLimit);
        out.cells.clear();
        out.rows = static_cast<uint32_t>(r);
        out.cols = static_cast<uint32_t>(c);
        if (auto res = out.cells.reserve(size_t(r) * size_t(c)); !res) return std::unexpected(res.error());
        double cur = start_v;
        for (int64_t i = 0; i < r * c; ++i) {
            bool finite = false;
            const double val = canonicalize_sheet_number(cur, finite);
            if (auto p = out.cells.push(finite ? FormulaValue::make_number(val)
                                               : FormulaValue::make_error("#NUM!")); !p) {
                return std::unexpected(p.error());
            }
            cur += step_v;
        }
        return {};
    }
    if (eq_ascii(fn_name, "TRANSPOSE")) {
        if (args.size() != 1) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const auto& arr = args[0];
        out.cells.clear();
        out.rows = arr.cols;
        out.cols = arr.rows;
        out.unknown_function = arr.unknown_function;
        out.omitted = false;
        if (auto res = out.cells.reserve(arr.cells.size()); !res) return std::unexpected(res.error());
        for (uint32_t c = 0; c < arr.cols; ++c) {
            for (uint32_t r = 0; r < arr.rows; ++r) {
                if (auto p = out.cells.push(arr.cells[size_t(r) * arr.cols + c]); !p) return std::unexpected(p.error());
            }
        }
        return {};
    }
    if (eq_ascii(fn_name, "SUMIFS")) {
        if (args.size() < 3 || ((args.size() - 1) % 2) != 0) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        const auto& sum_rng = args[0];
        for (std::size_t k = 1; k < args.size(); k += 2) {
            if (args[k].rows != sum_rng.rows || args[k].cols != sum_rng.cols) {
                return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            }
        }
        double total = 0.0;
        for (std::size_t idx = 0; idx < sum_rng.cells.size(); ++idx) {
            if (auto st = step(); !st) return st;
            bool ok_all = true;
            for (std::size_t k = 1; k < args.size(); k += 2) {
                if (!matches_criteria(args[k].cells[idx], scalar_of(args[k + 1]))) {
                    ok_all = false;
                    break;
                }
            }
            if (!ok_all) continue;
            const auto& sv = sum_rng.cells[idx];
            if (sv.kind == FormulaValue::Kind::Error) return make_scalar(env, sv, out);
            if (sv.kind == FormulaValue::Kind::Number) total += sv.number;
        }
        bool finite = false;
        const double res = canonicalize_sheet_number(total, finite);
        return make_scalar(env, finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!"), out);
    }
    if (eq_ascii(fn_name, "XLOOKUP")) {
        if (args.size() < 3 || args.size() > 6) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        const FormulaValue lv = scalar_of(args[0]);
        if (lv.kind == FormulaValue::Kind::Error) return make_scalar(env, lv, out);
        const auto& la = args[1];
        const auto& ra = args[2];
        if (la.rows == 0 || la.cols == 0 || ra.rows == 0 || ra.cols == 0) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        bool vertical = false;
        uint32_t len = 0;
        if (la.cols == 1 && ra.rows == la.rows) {
            vertical = true;
            len = la.rows;
        } else if (la.rows == 1 && ra.cols == la.cols) {
            vertical = false;
            len = la.cols;
        } else {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        int64_t match_mode = 0;
        if (args.size() >= 5 && !args[4].omitted && scalar_of(args[4]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue mv = scalar_of(args[4]);
            if (mv.kind == FormulaValue::Kind::Error) return make_scalar(env, mv, out);
            bool ok = false;
            const double dm = to_number(mv, ok);
            if (!ok || !double_to_i64_in_range(dm, -1, 2, match_mode)) {
                return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            }
        }
        int64_t search_mode = 1;
        if (args.size() >= 6 && !args[5].omitted && scalar_of(args[5]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue smv = scalar_of(args[5]);
            if (smv.kind == FormulaValue::Kind::Error) return make_scalar(env, smv, out);
            bool ok = false;
            const double ds = to_number(smv, ok);
            if (!ok || !double_to_i64_in_range(ds, -2, 2, search_mode) || search_mode == 0) {
                return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            }
        }
        if (match_mode == 2 && (search_mode == 2 || search_mode == -2)) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }

        uint32_t hit = len;
        auto lookup_at = [&](uint32_t idx) -> const FormulaValue& {
            return vertical ? la.cells[idx] : la.cells[idx];
        };
        if (match_mode == 0 && (search_mode == 2 || search_mode == -2)) {
            // Binary search (ascending for 2, descending for -2).
            const bool asc = (search_mode == 2);
            uint32_t lo = 0, hi = len;
            while (lo < hi) {
                if (auto st = step(); !st) return st;
                const uint32_t mid = lo + (hi - lo) / 2u;
                const int cmp = compare_excel_order(lookup_at(mid), lv);
                if (cmp == 0) { hit = mid; break; }
                if (asc ? (cmp < 0) : (cmp > 0)) lo = mid + 1u;
                else hi = mid;
            }
        } else if (match_mode == 0 || match_mode == 2) {
            const bool rev = (search_mode == -1);
            Text pat;
            if (match_mode == 2) {
                auto pt = to_text(lv);
                if (!pt) return std::unexpected(pt.error());
                pat = *pt;
            }
            for (uint32_t k = 0; k < len; ++k) {
                if (auto st = step(); !st) return st;
                const uint32_t idx = rev ? (len - 1u - k) : k;
                const FormulaValue& cand = lookup_at(idx);
                bool matched = false;
                if (match_mode == 0) {
                    matched = formula_values_equal(cand, lv);
                } else {
                    auto ct = to_text(cand);
                    if (!ct) return std::unexpected(ct.error());
                    matched = match_wildcard_ci(pat, *ct);
                }
                if (matched) { hit = idx; break; }
            }
        } else {
            // Approximate match: -1 (exact or next smaller), 1 (exact or next larger).
            const bool want_smaller = (match_mode == -1);
            const bool rev = (search_mode == -1);
            if (search_mode == 2 || search_mode == -2) {
                const bool asc = (search_mode == 2);
                uint32_t lo = 0, hi = len;
                while (lo < hi) {
                    if (auto st = step(); !st) return st;
                    const uint32_t mid = lo + (hi - lo) / 2u;
                    const int cmp = compare_excel_order(lookup_at(mid), lv);
                    if (cmp == 0) { hit = mid; break; }
                    if (asc ? (cmp < 0) : (cmp > 0)) lo = mid + 1u;
                    else hi = mid;
                }
                if (hit == len) {
                    if (asc) {
                        if (want_smaller && lo > 0) hit = lo - 1u;
                        else if (!want_smaller && lo < len) hit = lo;
                    } else {
                        if (want_smaller && lo < len) hit = lo;
                        else if (!want_smaller && lo > 0) hit = lo - 1u;
                    }
                }
            } else {
                for (uint32_t k = 0; k < len; ++k) {
                    if (auto st = step(); !st) return st;
                    const uint32_t idx = rev ? (len - 1u - k) : k;
                    const FormulaValue& cand = lookup_at(idx);
                    if (cand.kind == FormulaValue::Kind::Blank || cand.kind == FormulaValue::Kind::Error) continue;
                    if (cand.kind != lv.kind) continue;
                    const int cmp = compare_excel_order(cand, lv);
                    if (cmp == 0) { hit = idx; break; }
                    if (want_smaller && cmp < 0) {
                        if (hit == len || compare_excel_order(cand, lookup_at(hit)) > 0) hit = idx;
                    } else if (!want_smaller && cmp > 0) {
                        if (hit == len || compare_excel_order(cand, lookup_at(hit)) < 0) hit = idx;
                    }
                }
            }
        }

        if (hit == len) {
            if (args.size() >= 4 && !args[3].omitted) return copy_array(args[3], out);
            return make_scalar(env, FormulaValue::make_error("#N/A"), out);
        }
        out.cells.clear();
        out.unknown_function = false;
        out.omitted = false;
        if (vertical) {
            out.rows = 1;
            out.cols = ra.cols;
            if (auto res = out.cells.reserve(ra.cols); !res) return std::unexpected(res.error());
            for (uint32_t c = 0; c < ra.cols; ++c) {
                if (auto p = out.cells.push(ra.cells[size_t(hit) * ra.cols + c]); !p) return std::unexpected(p.error());
            }
        } else {
            out.rows = ra.rows;
            out.cols = 1;
            if (auto res = out.cells.reserve(ra.rows); !res) return std::unexpected(res.error());
            for (uint32_t r = 0; r < ra.rows; ++r) {
                if (auto p = out.cells.push(ra.cells[size_t(r) * ra.cols + hit]); !p) return std::unexpected(p.error());
            }
        }
        return {};
    }
    if (eq_ascii(fn_name, "FILTER")) {
        if (args.size() < 2 || args.size() > 3) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        const auto& arr = args[0];
        const auto& inc = args[1];
        bool by_row = false;
        if (inc.cols == 1 && inc.rows == arr.rows) by_row = true;
        else if (inc.rows == 1 && inc.cols == arr.cols) by_row = false;
        else return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);

        Vec<uint32_t> keep_idx(env.memory, Budget::staging);
        for (std::size_t i = 0; i < inc.cells.size(); ++i) {
            const auto& cv = inc.cells[i];
            if (cv.kind == FormulaValue::Kind::Error) return make_scalar(env, cv, out);
            bool take = false;
            if (cv.kind == FormulaValue::Kind::Bool) take = cv.boolean;
            else if (cv.kind == FormulaValue::Kind::Number) take = (cv.number != 0.0);
            else if (cv.kind == FormulaValue::Kind::Blank) take = false;
            else return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            if (take) {
                if (!keep_idx.push(static_cast<uint32_t>(i))) return budget;
            }
        }
        if (keep_idx.size() == 0) {
            if (args.size() == 3 && !args[2].omitted) return copy_array(args[2], out);
            return make_scalar(env, FormulaValue::make_error("#CALC!"), out);
        }
        out.cells.clear();
        out.unknown_function = false;
        out.omitted = false;
        if (by_row) {
            out.rows = static_cast<uint32_t>(keep_idx.size());
            out.cols = arr.cols;
            if (auto res = out.cells.reserve(size_t(out.rows) * out.cols); !res) return std::unexpected(res.error());
            for (std::size_t i = 0; i < keep_idx.size(); ++i) {
                const uint32_t r = keep_idx[i];
                for (uint32_t c = 0; c < arr.cols; ++c) {
                    if (auto p = out.cells.push(arr.cells[size_t(r) * arr.cols + c]); !p) return std::unexpected(p.error());
                }
            }
        } else {
            out.rows = arr.rows;
            out.cols = static_cast<uint32_t>(keep_idx.size());
            if (auto res = out.cells.reserve(size_t(out.rows) * out.cols); !res) return std::unexpected(res.error());
            for (uint32_t r = 0; r < arr.rows; ++r) {
                for (std::size_t i = 0; i < keep_idx.size(); ++i) {
                    const uint32_t c = keep_idx[i];
                    if (auto p = out.cells.push(arr.cells[size_t(r) * arr.cols + c]); !p) return std::unexpected(p.error());
                }
            }
        }
        return {};
    }
    if (eq_ascii(fn_name, "UNIQUE")) {
        if (args.size() < 1 || args.size() > 3) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        const auto& arr = args[0];
        bool by_col = false, exactly_once = false;
        if (args.size() >= 2 && !args[1].omitted && scalar_of(args[1]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue v = scalar_of(args[1]);
            if (v.kind == FormulaValue::Kind::Error) return make_scalar(env, v, out);
            bool ok = false;
            by_col = to_bool(v, ok);
            if (!ok) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        if (args.size() >= 3 && !args[2].omitted && scalar_of(args[2]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue v = scalar_of(args[2]);
            if (v.kind == FormulaValue::Kind::Error) return make_scalar(env, v, out);
            bool ok = false;
            exactly_once = to_bool(v, ok);
            if (!ok) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        const uint32_t count = by_col ? arr.cols : arr.rows;
        const uint32_t width = by_col ? arr.rows : arr.cols;
        if (count == 0 || width == 0) return make_scalar(env, FormulaValue::make_error("#CALC!"), out);

        auto tuple_eq = [&](uint32_t a, uint32_t b) noexcept -> bool {
            for (uint32_t k = 0; k < width; ++k) {
                const FormulaValue& va = by_col ? arr.cells[size_t(k) * arr.cols + a]
                                                : arr.cells[size_t(a) * arr.cols + k];
                const FormulaValue& vb = by_col ? arr.cells[size_t(k) * arr.cols + b]
                                                : arr.cells[size_t(b) * arr.cols + k];
                if (!formula_values_equal(va, vb)) return false;
            }
            return true;
        };

        Vec<uint32_t> uniq_idx(env.memory, Budget::staging);
        Vec<uint32_t> uniq_cnt(env.memory, Budget::staging);
        for (uint32_t i = 0; i < count; ++i) {
            if (auto st = step(); !st) return st;
            std::size_t found = uniq_idx.size();
            for (std::size_t j = 0; j < uniq_idx.size(); ++j) {
                if (tuple_eq(uniq_idx[j], i)) { found = j; break; }
            }
            if (found < uniq_idx.size()) {
                ++uniq_cnt[found];
            } else {
                if (!uniq_idx.push(i) || !uniq_cnt.push(1u)) return budget;
            }
        }
        Vec<uint32_t> keep_idx(env.memory, Budget::staging);
        for (std::size_t j = 0; j < uniq_idx.size(); ++j) {
            if (!exactly_once || uniq_cnt[j] == 1u) {
                if (!keep_idx.push(uniq_idx[j])) return budget;
            }
        }
        if (keep_idx.size() == 0) return make_scalar(env, FormulaValue::make_error("#CALC!"), out);
        out.cells.clear();
        out.unknown_function = false;
        out.omitted = false;
        if (!by_col) {
            out.rows = static_cast<uint32_t>(keep_idx.size());
            out.cols = arr.cols;
            if (auto res = out.cells.reserve(size_t(out.rows) * out.cols); !res) return std::unexpected(res.error());
            for (std::size_t i = 0; i < keep_idx.size(); ++i) {
                const uint32_t r = keep_idx[i];
                for (uint32_t c = 0; c < arr.cols; ++c) {
                    if (auto p = out.cells.push(arr.cells[size_t(r) * arr.cols + c]); !p) return std::unexpected(p.error());
                }
            }
        } else {
            out.rows = arr.rows;
            out.cols = static_cast<uint32_t>(keep_idx.size());
            if (auto res = out.cells.reserve(size_t(out.rows) * out.cols); !res) return std::unexpected(res.error());
            for (uint32_t r = 0; r < arr.rows; ++r) {
                for (std::size_t i = 0; i < keep_idx.size(); ++i) {
                    const uint32_t c = keep_idx[i];
                    if (auto p = out.cells.push(arr.cells[size_t(r) * arr.cols + c]); !p) return std::unexpected(p.error());
                }
            }
        }
        return {};
    }
    if (eq_ascii(fn_name, "NPV")) {
        if (args.size() < 2) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue rv = scalar_of(args[0]);
        if (rv.kind == FormulaValue::Kind::Error) return make_scalar(env, rv, out);
        bool okr = false;
        const double rate = to_number(rv, okr);
        if (!okr) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        if (rate == -1.0) return make_scalar(env, FormulaValue::make_error("#DIV/0!"), out);
        const double base = 1.0 + rate;
        double total = 0.0;
        uint32_t period = 0;
        for (std::size_t i = 1; i < args.size(); ++i) {
            if (args[i].omitted) continue;
            const bool is_sc = args[i].is_scalar();
            for (std::size_t j = 0; j < args[i].cells.size(); ++j) {
                const auto& v = args[i].cells[j];
                if (v.kind == FormulaValue::Kind::Error) return make_scalar(env, v, out);
                double cf = 0.0;
                if (v.kind == FormulaValue::Kind::Number) {
                    cf = v.number;
                } else if (is_sc) {
                    bool okv = false;
                    cf = to_number(v, okv);
                    if (!okv) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
                } else {
                    continue;
                }
                ++period;
                const double denom = std::pow(base, static_cast<double>(period));
                if (!std::isfinite(denom) || denom == 0.0) {
                    return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
                }
                total += cf / denom;
            }
        }
        bool finite = false;
        const double res = canonicalize_sheet_number(total, finite);
        return make_scalar(env, finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!"), out);
    }
    if (eq_ascii(fn_name, "XIRR")) {
        if (args.size() < 2 || args.size() > 3) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        const auto& vals_arr = args[0];
        const auto& dates_arr = args[1];
        const std::size_t n = vals_arr.cells.size();
        if (n < 2 || n != dates_arr.cells.size()) {
            return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
        }
        Vec<double> cfs(env.memory, Budget::staging);
        Vec<double> years(env.memory, Budget::staging);
        if (auto r = cfs.reserve(n); !r) return std::unexpected(r.error());
        if (auto r = years.reserve(n); !r) return std::unexpected(r.error());
        bool has_pos = false, has_neg = false;
        double d0 = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            const auto& vv = vals_arr.cells[i];
            const auto& dv = dates_arr.cells[i];
            if (vv.kind == FormulaValue::Kind::Error) return make_scalar(env, vv, out);
            if (dv.kind == FormulaValue::Kind::Error) return make_scalar(env, dv, out);
            if (vv.kind != FormulaValue::Kind::Number || dv.kind != FormulaValue::Kind::Number) {
                return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            }
            const double cf = vv.number;
            const double dt = std::floor(dv.number);
            if (!std::isfinite(cf) || !std::isfinite(dt)) {
                return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
            }
            if (i == 0) d0 = dt;
            else if (dt < d0) return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
            if (cf > 0.0) has_pos = true;
            if (cf < 0.0) has_neg = true;
            if (!cfs.push(cf) || !years.push((dt - d0) / 365.0)) return budget;
        }
        if (!has_pos || !has_neg) return make_scalar(env, FormulaValue::make_error("#NUM!"), out);

        double guess = 0.1;
        if (args.size() >= 3 && !args[2].omitted && scalar_of(args[2]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue gv = scalar_of(args[2]);
            if (gv.kind == FormulaValue::Kind::Error) return make_scalar(env, gv, out);
            bool okg = false;
            guess = to_number(gv, okg);
            if (!okg) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            if (!std::isfinite(guess) || guess <= -1.0) {
                return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
            }
        }

        auto eval_npv = [&](double r, double& f, double& df) noexcept -> bool {
            const double one_plus = 1.0 + r;
            if (one_plus <= 0.0 || !std::isfinite(one_plus)) return false;
            f = 0.0;
            df = 0.0;
            for (std::size_t i = 0; i < n; ++i) {
                const double t = years[i];
                const double disc = std::pow(one_plus, -t);
                if (!std::isfinite(disc)) return false;
                f += cfs[i] * disc;
                df += -t * cfs[i] * disc / one_plus;
            }
            return std::isfinite(f) && std::isfinite(df);
        };

        // Damped Newton-Raphson first.
        bool converged = false;
        double rate = guess;
        for (int iter = 0; iter < 100; ++iter) {
            if (auto st = step(); !st) return st;
            double f = 0.0, df = 0.0;
            if (!eval_npv(rate, f, df)) break;
            if (std::fabs(f) < 1e-10) { converged = true; break; }
            if (std::fabs(df) < 1e-15) break;
            double dr = f / df;
            if (!std::isfinite(dr)) break;
            double next = rate - dr;
            if (next <= -1.0) next = (rate - 1.0) * 0.5;
            double nf = 0.0, ndf = 0.0;
            for (int ls = 0; ls < 12; ++ls) {
                if (eval_npv(next, nf, ndf) && std::fabs(nf) <= std::fabs(f) * 1.05) break;
                next = 0.5 * (rate + next);
            }
            if (std::fabs(next - rate) < 1e-11 && std::fabs(nf) < 1e-7) {
                rate = next;
                converged = true;
                break;
            }
            rate = next;
        }

        // Deterministic bracketed bisection fallback.
        if (!converged) {
            static constexpr double kGrid[] = {
                -0.999999, -0.99, -0.9, -0.5, -0.1, 0.0, 0.1, 0.5,
                1.0, 2.0, 5.0, 10.0, 50.0, 100.0, 1000.0
            };
            constexpr std::size_t kGridN = sizeof(kGrid) / sizeof(kGrid[0]);
            for (std::size_t gi = 0; gi + 1 < kGridN && !converged; ++gi) {
                double lo = kGrid[gi], hi = kGrid[gi + 1];
                double flo = 0.0, dflo = 0.0, fhi = 0.0, dfhi = 0.0;
                if (!eval_npv(lo, flo, dflo) || !eval_npv(hi, fhi, dfhi)) continue;
                if (std::fabs(flo) < 1e-10) { rate = lo; converged = true; break; }
                if (std::fabs(fhi) < 1e-10) { rate = hi; converged = true; break; }
                if ((flo < 0.0 && fhi > 0.0) || (flo > 0.0 && fhi < 0.0)) {
                    for (int bi = 0; bi < 100; ++bi) {
                        if (auto st = step(); !st) return st;
                        const double mid = 0.5 * (lo + hi);
                        double fm = 0.0, dfm = 0.0;
                        if (!eval_npv(mid, fm, dfm)) break;
                        if (std::fabs(fm) < 1e-10 || (hi - lo) < 1e-12) {
                            rate = mid;
                            converged = true;
                            break;
                        }
                        if ((flo < 0.0 && fm < 0.0) || (flo > 0.0 && fm > 0.0)) {
                            lo = mid;
                            flo = fm;
                        } else {
                            hi = mid;
                            fhi = fm;
                        }
                    }
                }
            }
        }
        if (!converged) return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
        bool finite = false;
        const double res = canonicalize_sheet_number(rate, finite);
        return make_scalar(env, finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!"), out);
    }
    if (eq_ascii(fn_name, "SUMPRODUCT")) {
        if (args.size() == 0) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const uint32_t exp_r = args[0].rows;
        const uint32_t exp_c = args[0].cols;
        for (std::size_t i = 1; i < args.size(); ++i) {
            if (args[i].rows != exp_r || args[i].cols != exp_c) {
                return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            }
        }
        const std::size_t total = size_t(exp_r) * size_t(exp_c);
        double sum = 0.0;
        for (std::size_t idx = 0; idx < total; ++idx) {
            if (auto st = step(); !st) return st;
            double prod = 1.0;
            for (std::size_t i = 0; i < args.size(); ++i) {
                const auto& v = args[i].cells[idx];
                if (v.kind == FormulaValue::Kind::Error) return make_scalar(env, v, out);
                if (v.kind == FormulaValue::Kind::Number) prod *= v.number;
                else prod = 0.0;
            }
            sum += prod;
        }
        bool finite = false;
        const double res = canonicalize_sheet_number(sum, finite);
        return make_scalar(env, finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!"), out);
    }
    if (eq_ascii(fn_name, "ROW")) {
        if (args.size() == 0) {
            return make_scalar(env, FormulaValue::make_number(static_cast<double>(ctx.current_row0() + 1u)), out);
        }
        if (args.size() == 1 && args[0].has_ref_row) {
            return make_scalar(env, FormulaValue::make_number(static_cast<double>(args[0].ref_row0 + 1u)), out);
        }
        return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
    }
    if (eq_ascii(fn_name, "COUNTIF") || eq_ascii(fn_name, "COUNTIFS")) {
        const bool is_single = eq_ascii(fn_name, "COUNTIF");
        if (is_single ? (args.size() != 2) : (args.size() < 2 || (args.size() % 2) != 0)) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        const std::size_t n_pairs = args.size() / 2;
        const uint32_t rng_r = args[0].rows;
        const uint32_t rng_c = args[0].cols;
        for (std::size_t p = 1; p < n_pairs; ++p) {
            if (args[p * 2].rows != rng_r || args[p * 2].cols != rng_c) {
                return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            }
        }
        uint32_t out_r = 1, out_c = 1;
        for (std::size_t p = 0; p < n_pairs; ++p) {
            if (args[p * 2 + 1].rows > out_r) out_r = args[p * 2 + 1].rows;
            if (args[p * 2 + 1].cols > out_c) out_c = args[p * 2 + 1].cols;
        }
        if (uint64_t(out_r) * uint64_t(out_c) > 65536u) return std::unexpected(InternalError::SecurityLimit);
        out.cells.clear();
        out.rows = out_r;
        out.cols = out_c;
        out.unknown_function = false;
        out.omitted = false;
        if (auto res = out.cells.reserve(size_t(out_r) * size_t(out_c)); !res) return std::unexpected(res.error());
        const std::size_t rng_cells = args[0].cells.size();
        for (uint32_t r = 0; r < out_r; ++r) {
            for (uint32_t c = 0; c < out_c; ++c) {
                if (auto st = step(); !st) return st;
                bool shape_ok = true;
                for (std::size_t p = 0; p < n_pairs; ++p) {
                    const auto& cr = args[p * 2 + 1];
                    if ((cr.rows != 1 && r >= cr.rows) || (cr.cols != 1 && c >= cr.cols)) {
                        shape_ok = false;
                        break;
                    }
                }
                if (!shape_ok) {
                    if (auto pu = out.cells.push(FormulaValue::make_error("#N/A")); !pu) return std::unexpected(pu.error());
                    continue;
                }
                uint64_t cnt = 0;
                for (std::size_t idx = 0; idx < rng_cells; ++idx) {
                    bool all_ok = true;
                    for (std::size_t p = 0; p < n_pairs; ++p) {
                        const auto& cr = args[p * 2 + 1];
                        const uint32_t cr_r = (cr.rows == 1) ? 0u : r;
                        const uint32_t cr_c = (cr.cols == 1) ? 0u : c;
                        const auto& cv = cr.cells[size_t(cr_r) * cr.cols + cr_c];
                        if (!matches_criteria(args[p * 2].cells[idx], cv)) {
                            all_ok = false;
                            break;
                        }
                    }
                    if (all_ok) ++cnt;
                }
                if (auto pu = out.cells.push(FormulaValue::make_number(static_cast<double>(cnt))); !pu) {
                    return std::unexpected(pu.error());
                }
            }
        }
        return {};
    }
    if (eq_ascii(fn_name, "MATCH")) {
        if (args.size() < 2 || args.size() > 3) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        const FormulaValue lv = scalar_of(args[0]);
        if (lv.kind == FormulaValue::Kind::Error) return make_scalar(env, lv, out);
        const auto& arr = args[1];
        if (arr.rows != 1 && arr.cols != 1) {
            return make_scalar(env, FormulaValue::make_error("#N/A"), out);
        }
        int64_t match_type = 1;
        if (args.size() == 3 && !args[2].omitted && scalar_of(args[2]).kind != FormulaValue::Kind::Blank) {
            const FormulaValue mtv = scalar_of(args[2]);
            if (mtv.kind == FormulaValue::Kind::Error) return make_scalar(env, mtv, out);
            bool ok = false;
            const double dm = to_number(mtv, ok);
            if (!ok || !std::isfinite(dm)) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            match_type = (dm == 0.0) ? 0 : (dm > 0.0 ? 1 : -1);
        }
        const std::size_t n = arr.cells.size();
        if (match_type == 0) {
            Text pat;
            bool use_wc = false;
            if (lv.kind == FormulaValue::Kind::Text) {
                pat = lv.text;
                use_wc = has_wildcard(pat);
            }
            for (std::size_t i = 0; i < n; ++i) {
                if (auto st = step(); !st) return st;
                const auto& cand = arr.cells[i];
                bool hit = false;
                if (use_wc && cand.kind == FormulaValue::Kind::Text) hit = match_wildcard_ci(pat, cand.text);
                else hit = formula_values_equal(cand, lv);
                if (hit) return make_scalar(env, FormulaValue::make_number(static_cast<double>(i + 1)), out);
            }
            return make_scalar(env, FormulaValue::make_error("#N/A"), out);
        }
        std::size_t best = n;
        for (std::size_t i = 0; i < n; ++i) {
            if (auto st = step(); !st) return st;
            const auto& cand = arr.cells[i];
            if (cand.kind == FormulaValue::Kind::Blank || cand.kind == FormulaValue::Kind::Error) continue;
            if (cand.kind != lv.kind) continue;
            const int cmp = compare_excel_order(cand, lv);
            if (cmp == 0) return make_scalar(env, FormulaValue::make_number(static_cast<double>(i + 1)), out);
            if (match_type > 0 && cmp < 0) {
                best = i;
            } else if (match_type < 0 && cmp > 0) {
                best = i;
            } else {
                break;
            }
        }
        if (best == n) return make_scalar(env, FormulaValue::make_error("#N/A"), out);
        return make_scalar(env, FormulaValue::make_number(static_cast<double>(best + 1)), out);
    }
    return eval_text_or_extended(fn_name, args, out);
}

} // namespace ox::sheet::formula
