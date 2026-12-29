/**
 * @file FormulaParser.cpp
 * @brief Expression grammar, reference conversion and dependency extraction.
 */

#include "FormulaParser.hpp"

#include <cstdio>
#include <cstring>

namespace ox::sheet::formula {

auto FormulaParser::parse_expr(FormulaArrayValue& out) noexcept -> Expected<void> {
    DepthGuard guard(limits);
    if (!guard.active) return std::unexpected(InternalError::SecurityLimit);
    if (auto r = step(); !r) return r;
    return parse_cmp(out);
}

auto FormulaParser::parse_cmp(FormulaArrayValue& out) noexcept -> Expected<void> {
    if (auto r = parse_concat(out); !r) return r;
    for (;;) {
        skip_ws();
        int op = 0; // 1:=, 2:<>, 3:<, 4:<=, 5:>, 6:>=
        if (pos + 1 < src.size() && src[pos] == '<' && src[pos + 1] == '>') { op = 2; pos += 2; }
        else if (pos + 1 < src.size() && src[pos] == '<' && src[pos + 1] == '=') { op = 4; pos += 2; }
        else if (pos + 1 < src.size() && src[pos] == '>' && src[pos + 1] == '=') { op = 6; pos += 2; }
        else if (pos < src.size() && src[pos] == '=') { op = 1; ++pos; }
        else if (pos < src.size() && src[pos] == '<') { op = 3; ++pos; }
        else if (pos < src.size() && src[pos] == '>') { op = 5; ++pos; }
        else break;

        FormulaArrayValue rhs(env);
        if (auto r = parse_concat(rhs); !r) return r;
        if (auto r = eval_binary_broadcast(out, rhs, out, [&](const FormulaValue& lv, const FormulaValue& rv, FormulaValue& fv) noexcept -> Expected<void> {
            if (lv.kind == FormulaValue::Kind::Error) { fv = lv; return {}; }
            if (rv.kind == FormulaValue::Kind::Error) { fv = rv; return {}; }
            int cmp = 0;
            if (lv.kind == FormulaValue::Kind::Text || rv.kind == FormulaValue::Kind::Text) {
                auto lt = to_text(lv); if (!lt) return std::unexpected(lt.error());
                auto rt = to_text(rv); if (!rt) return std::unexpected(rt.error());
                cmp = compare_text_ci(*lt, *rt);
            } else {
                bool ok1 = false, ok2 = false;
                const double a = to_number(lv, ok1), b = to_number(rv, ok2);
                cmp = (std::fabs(a - b) <= 1e-12) ? 0 : (a < b ? -1 : 1);
            }
            bool res = false;
            switch (op) {
            case 1: res = (cmp == 0); break;
            case 2: res = (cmp != 0); break;
            case 3: res = (cmp < 0); break;
            case 4: res = (cmp <= 0); break;
            case 5: res = (cmp > 0); break;
            case 6: res = (cmp >= 0); break;
            }
            fv = FormulaValue::make_bool(res);
            return {};
        }); !r) return r;
    }
    return {};
}

auto FormulaParser::parse_concat(FormulaArrayValue& out) noexcept -> Expected<void> {
    if (auto r = parse_add(out); !r) return r;
    for (;;) {
        skip_ws();
        if (pos >= src.size() || src[pos] != '&') break;
        ++pos;
        FormulaArrayValue rhs(env);
        if (auto r = parse_add(rhs); !r) return r;
        if (auto r = eval_binary_broadcast(out, rhs, out, [&](const FormulaValue& lv, const FormulaValue& rv, FormulaValue& fv) noexcept -> Expected<void> {
            if (lv.kind == FormulaValue::Kind::Error) { fv = lv; return {}; }
            if (rv.kind == FormulaValue::Kind::Error) { fv = rv; return {}; }
            auto lt = to_text(lv); if (!lt) return std::unexpected(lt.error());
            auto rt = to_text(rv); if (!rt) return std::unexpected(rt.error());
            Writer w(env);
            w << *lt << *rt;
            if (!w.good()) return budget;
            auto joined = keep(strings, w.text());
            if (!joined) return std::unexpected(joined.error());
            fv = FormulaValue::make_text(*joined);
            return {};
        }); !r) return r;
    }
    return {};
}

auto FormulaParser::parse_add(FormulaArrayValue& out) noexcept -> Expected<void> {
    if (auto r = parse_mul(out); !r) return r;
    for (;;) {
        skip_ws();
        if (pos >= src.size() || (src[pos] != '+' && src[pos] != '-')) break;
        const char op = src[pos++];
        FormulaArrayValue rhs(env);
        if (auto r = parse_mul(rhs); !r) return r;
        if (auto r = eval_binary_broadcast(out, rhs, out, [&](const FormulaValue& lv, const FormulaValue& rv, FormulaValue& fv) noexcept -> Expected<void> {
            if (lv.kind == FormulaValue::Kind::Error) { fv = lv; return {}; }
            if (rv.kind == FormulaValue::Kind::Error) { fv = rv; return {}; }
            bool ok1 = false, ok2 = false;
            const double a = to_number(lv, ok1), b = to_number(rv, ok2);
            if (!ok1 || !ok2) { fv = FormulaValue::make_error("#VALUE!"); return {}; }
            bool finite = false;
            const double res = canonicalize_sheet_number((op == '+') ? (a + b) : (a - b), finite);
            fv = finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!");
            return {};
        }); !r) return r;
    }
    return {};
}

auto FormulaParser::parse_mul(FormulaArrayValue& out) noexcept -> Expected<void> {
    if (auto r = parse_pow(out); !r) return r;
    for (;;) {
        skip_ws();
        if (pos >= src.size() || (src[pos] != '*' && src[pos] != '/')) break;
        const char op = src[pos++];
        FormulaArrayValue rhs(env);
        if (auto r = parse_pow(rhs); !r) return r;
        if (auto r = eval_binary_broadcast(out, rhs, out, [&](const FormulaValue& lv, const FormulaValue& rv, FormulaValue& fv) noexcept -> Expected<void> {
            if (lv.kind == FormulaValue::Kind::Error) { fv = lv; return {}; }
            if (rv.kind == FormulaValue::Kind::Error) { fv = rv; return {}; }
            bool ok1 = false, ok2 = false;
            const double a = to_number(lv, ok1), b = to_number(rv, ok2);
            if (!ok1 || !ok2) { fv = FormulaValue::make_error("#VALUE!"); return {}; }
            if (op == '/' && b == 0.0) { fv = FormulaValue::make_error("#DIV/0!"); return {}; }
            bool finite = false;
            const double res = canonicalize_sheet_number((op == '*') ? (a * b) : (a / b), finite);
            fv = finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!");
            return {};
        }); !r) return r;
    }
    return {};
}

auto FormulaParser::parse_pow(FormulaArrayValue& out) noexcept -> Expected<void> {
    if (auto r = parse_unary(out); !r) return r;
    for (;;) {
        skip_ws();
        if (pos >= src.size() || src[pos] != '^') break;
        ++pos;
        FormulaArrayValue rhs(env);
        if (auto r = parse_unary(rhs); !r) return r;
        if (auto r = eval_binary_broadcast(out, rhs, out, [&](const FormulaValue& lv, const FormulaValue& rv, FormulaValue& fv) noexcept -> Expected<void> {
            if (lv.kind == FormulaValue::Kind::Error) { fv = lv; return {}; }
            if (rv.kind == FormulaValue::Kind::Error) { fv = rv; return {}; }
            bool ok1 = false, ok2 = false;
            const double a = to_number(lv, ok1), b = to_number(rv, ok2);
            if (!ok1 || !ok2) { fv = FormulaValue::make_error("#VALUE!"); return {}; }
            if (a == 0.0 && b < 0.0) { fv = FormulaValue::make_error("#DIV/0!"); return {}; }
            bool finite = false;
            const double res = canonicalize_sheet_number(std::pow(a, b), finite);
            fv = finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!");
            return {};
        }); !r) return r;
    }
    return {};
}

auto FormulaParser::parse_unary(FormulaArrayValue& out) noexcept -> Expected<void> {
    skip_ws();
    bool has_sign = false;
    uint32_t minus_count = 0;
    while (pos < src.size() && (src[pos] == '+' || src[pos] == '-')) {
        if (auto r = step(); !r) return r;
        has_sign = true;
        if (src[pos] == '-') ++minus_count;
        ++pos;
        skip_ws();
    }
    if (auto r = parse_primary(out); !r) return r;
    skip_ws();
    while (pos < src.size() && src[pos] == '%') {
        ++pos;
        for (std::size_t i = 0; i < out.cells.size(); ++i) {
            const FormulaValue v = out.cells[i];
            if (v.kind == FormulaValue::Kind::Error) continue;
            bool ok = false;
            const double d = to_number(v, ok);
            if (!ok) { out.cells[i] = FormulaValue::make_error("#VALUE!"); continue; }
            bool finite = false;
            const double res = canonicalize_sheet_number(d / 100.0, finite);
            out.cells[i] = finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!");
        }
        skip_ws();
    }
    if (has_sign) {
        const bool negate = (minus_count & 1u) != 0u;
        for (std::size_t i = 0; i < out.cells.size(); ++i) {
            const FormulaValue v = out.cells[i];
            if (v.kind == FormulaValue::Kind::Error) continue;
            bool ok = false;
            const double d = to_number(v, ok);
            if (!ok) { out.cells[i] = FormulaValue::make_error("#VALUE!"); continue; }
            bool finite = false;
            const double res = canonicalize_sheet_number(negate ? -d : d, finite);
            out.cells[i] = finite ? FormulaValue::make_number(res) : FormulaValue::make_error("#NUM!");
        }
    }
    return {};
}

auto FormulaParser::eval_range(Text sheet, uint32_t r0, uint32_t c0, uint32_t r1, uint32_t c1,
                FormulaArrayValue& out) noexcept -> Expected<void> {
    if (r0 > r1) std::swap(r0, r1);
    if (c0 > c1) std::swap(c0, c1);
    const uint32_t rows = r1 - r0 + 1;
    const uint32_t cols = c1 - c0 + 1;
    if (uint64_t(rows) * cols > 65536u) return std::unexpected(InternalError::SecurityLimit);
    out.cells.clear();
    out.rows = rows;
    out.cols = cols;
    out.ref_row0 = r0;
    out.ref_col0 = c0;
    out.has_ref_row = true;
    out.has_ref_col = true;
    if (auto r = out.cells.reserve(size_t(rows) * cols); !r) return std::unexpected(r.error());
    const Text target_sheet = sheet.empty() ? current_sheet : sheet;
    for (uint32_t r = r0; r <= r1; ++r) {
        for (uint32_t c = c0; c <= c1; ++c) {
            if (auto st = step(); !st) return st;
            FormulaValue cv{};
            if (auto res = ctx.resolve_cell(target_sheet, r, c, cv); !res) return std::unexpected(res.error());
            if (auto p = out.cells.push(cv); !p) return std::unexpected(p.error());
        }
    }
    return {};
}

auto FormulaParser::parse_primary(FormulaArrayValue& out) noexcept -> Expected<void> {
    skip_ws();
    if (pos >= src.size()) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);

    // Parenthesized expression.
    if (src[pos] == '(') {
        ++pos;
        if (auto r = parse_expr(out); !r) return r;
        skip_ws();
        if (pos < src.size() && src[pos] == ')') ++pos;
        return {};
    }

    // Array constant literal: {1,2;3,4}
    if (src[pos] == '{') {
        ++pos;
        out.cells.clear();
        out.rows = 0;
        out.cols = 0;
        out.has_ref_row = false;
        out.has_ref_col = false;
        out.unknown_function = false;
        out.omitted = false;
        uint32_t cur_cols = 0;
        bool row_open = false;
        bool jagged = false;
        for (;;) {
            skip_ws();
            if (pos >= src.size()) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            if (src[pos] == '}') { ++pos; break; }
            // Parse single constant element: optional +/-, number / string / error / TRUE / FALSE.
            FormulaValue elem = FormulaValue::make_error("#VALUE!");
            int sign = 0;
            if (src[pos] == '+' || src[pos] == '-') { sign = (src[pos] == '-') ? -1 : 1; ++pos; skip_ws(); }
            if (pos < src.size() && src[pos] == '"' && sign == 0) {
                ++pos;
                Writer sw(env);
                while (pos < src.size()) {
                    if (src[pos] == '"') {
                        if (pos + 1 < src.size() && src[pos + 1] == '"') { sw << "\""; pos += 2; continue; }
                        ++pos;
                        break;
                    }
                    sw << Text(&src[pos++], 1);
                }
                if (!sw.good()) return budget;
                auto ks = keep(strings, sw.text());
                if (!ks) return std::unexpected(ks.error());
                elem = FormulaValue::make_text(*ks);
            } else if (pos < src.size() && src[pos] == '#' && sign == 0) {
                const std::size_t es = pos++;
                while (pos < src.size() && (is_alpha(src[pos]) || is_digit(src[pos]) || src[pos] == '/' || src[pos] == '!' || src[pos] == '?')) {
                    const char ec = src[pos++];
                    if (ec == '!' || ec == '?') break;
                }
                auto ke = keep(strings, src.substr(es, pos - es));
                if (!ke) return std::unexpected(ke.error());
                elem = FormulaValue::make_error(*ke);
            } else if (pos < src.size() && (is_digit(src[pos]) || (src[pos] == '.' && pos + 1 < src.size() && is_digit(src[pos + 1])))) {
                const std::size_t ns = pos;
                while (pos < src.size() && (is_digit(src[pos]) || src[pos] == '.')) ++pos;
                if (pos < src.size() && (src[pos] == 'e' || src[pos] == 'E')) {
                    ++pos;
                    if (pos < src.size() && (src[pos] == '+' || src[pos] == '-')) ++pos;
                    while (pos < src.size() && is_digit(src[pos])) ++pos;
                }
                double dv = 0.0;
                if (parse_double(src.substr(ns, pos - ns), dv)) {
                    if (sign < 0) dv = -dv;
                    elem = FormulaValue::make_number(dv == 0.0 ? 0.0 : dv);
                }
            } else if (pos < src.size() && is_alpha(src[pos]) && sign == 0) {
                const std::size_t bs = pos;
                while (pos < src.size() && is_alpha(src[pos])) ++pos;
                const Text kw = src.substr(bs, pos - bs);
                if (eq_ascii(kw, "TRUE")) elem = FormulaValue::make_bool(true);
                else if (eq_ascii(kw, "FALSE")) elem = FormulaValue::make_bool(false);
            }
            if (out.cells.size() >= 65536u) return std::unexpected(InternalError::SecurityLimit);
            if (auto p = out.cells.push(elem); !p) return std::unexpected(p.error());
            row_open = true;
            ++cur_cols;
            skip_ws();
            if (pos < src.size() && src[pos] == ',') { ++pos; continue; }
            if (pos < src.size() && src[pos] == ';') {
                ++pos;
                if (out.rows == 0) out.cols = cur_cols;
                else if (cur_cols != out.cols) jagged = true;
                ++out.rows;
                cur_cols = 0;
                row_open = false;
                continue;
            }
            if (pos < src.size() && src[pos] == '}') { ++pos; break; }
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        if (row_open) {
            if (out.rows == 0) out.cols = cur_cols;
            else if (cur_cols != out.cols) jagged = true;
            ++out.rows;
        }
        if (out.rows == 0 || out.cols == 0 || jagged) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        return {};
    }

    // String literal.
    if (src[pos] == '"') {
        ++pos;
        Writer w(env);
        while (pos < src.size()) {
            if (src[pos] == '"') {
                if (pos + 1 < src.size() && src[pos + 1] == '"') { w << "\""; pos += 2; continue; }
                ++pos;
                break;
            }
            w << Text(&src[pos++], 1);
        }
        if (!w.good()) return budget;
        auto s = keep(strings, w.text());
        if (!s) return std::unexpected(s.error());
        return make_scalar(env, FormulaValue::make_text(*s), out);
    }

    // Error literal (#DIV/0!, #N/A, #REF!, #VALUE!, #NAME?, #NUM!, #SPILL!).
    if (src[pos] == '#') {
        const std::size_t s = pos++;
        while (pos < src.size() && (is_alpha(src[pos]) || is_digit(src[pos]) || src[pos] == '/' || src[pos] == '!' || src[pos] == '?')) {
            const char c = src[pos++];
            if (c == '!' || c == '?') break;
        }
        auto e = keep(strings, src.substr(s, pos - s));
        if (!e) return std::unexpected(e.error());
        return make_scalar(env, FormulaValue::make_error(*e), out);
    }

    // Number literal.
    if (is_digit(src[pos]) || (src[pos] == '.' && pos + 1 < src.size() && is_digit(src[pos + 1]))) {
        const std::size_t s = pos;
        while (pos < src.size() && (is_digit(src[pos]) || src[pos] == '.')) ++pos;
        if (pos < src.size() && (src[pos] == 'e' || src[pos] == 'E')) {
            ++pos;
            if (pos < src.size() && (src[pos] == '+' || src[pos] == '-')) ++pos;
            while (pos < src.size() && is_digit(src[pos])) ++pos;
        }
        double val = 0.0;
        if (!parse_double(src.substr(s, pos - s), val)) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        return make_scalar(env, FormulaValue::make_number(val), out);
    }

    // Quoted sheet prefix: 'Sheet Name'!A1[:B2]
    Text sheet_prefix;
    if (src[pos] == '\'') {
        ++pos;
        Writer sw(env);
        while (pos < src.size()) {
            if (src[pos] == '\'') {
                if (pos + 1 < src.size() && src[pos + 1] == '\'') { sw << "'"; pos += 2; continue; }
                ++pos;
                break;
            }
            sw << Text(&src[pos++], 1);
        }
        if (pos < src.size() && src[pos] == '!') ++pos;
        if (!sw.good()) return budget;
        auto sc = keep(strings, sw.text());
        if (!sc) return std::unexpected(sc.error());
        sheet_prefix = *sc;
    }

    // Identifier / cell ref / range / function call.
    const std::size_t tok_s = pos;
    while (pos < src.size() && (is_ident_char(src[pos]) || src[pos] == '$')) ++pos;
    if (pos == tok_s) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
    Text tok = src.substr(tok_s, pos - tok_s);

    // Unquoted sheet prefix: Sheet2!A1[:B2]
    if (sheet_prefix.empty() && pos < src.size() && src[pos] == '!') {
        sheet_prefix = tok;
        ++pos;
        const std::size_t ref_s = pos;
        while (pos < src.size() && (is_ident_char(src[pos]) || src[pos] == '$')) ++pos;
        tok = src.substr(ref_s, pos - ref_s);
    }

    // Function call.
    skip_ws();
    if (sheet_prefix.empty() && pos < src.size() && src[pos] == '(') {
        ++pos;
        Vec<FormulaArrayValue> args(env.memory, Budget::staging);
        skip_ws();
        if (pos < src.size() && src[pos] != ')') {
            for (;;) {
                skip_ws();
                FormulaArrayValue arg(env);
                if (pos < src.size() && (src[pos] == ',' || src[pos] == ')')) {
                    arg.omitted = true;
                } else {
                    if (auto r = parse_expr(arg); !r) return r;
                }
                if (auto p = args.push(std::move(arg)); !p) return std::unexpected(p.error());
                skip_ws();
                if (pos < src.size() && src[pos] == ',') { ++pos; continue; }
                break;
            }
        }
        if (pos < src.size() && src[pos] == ')') ++pos;
        if (auto r = eval_function(tok, args, out); !r) return r;
        if (!eq_ascii(tok, "IF") && !eq_ascii(tok, "IFERROR") && !eq_ascii(tok, "IFNA")) {
            for (std::size_t i = 0; i < args.size(); ++i) {
                if (args[i].unknown_function) { out.unknown_function = true; break; }
            }
        }
        return {};
    }

    // Range or single cell reference.
    uint32_t r0 = 0, c0 = 0;
    if (parse_a1_cell_simple(tok, r0, c0)) {
        uint32_t r1 = r0, c1 = c0;
        if (pos < src.size() && src[pos] == ':') {
            ++pos;
            const std::size_t rhs_s = pos;
            while (pos < src.size() && (is_ident_char(src[pos]) || src[pos] == '$')) ++pos;
            if (!parse_a1_cell_simple(src.substr(rhs_s, pos - rhs_s), r1, c1)) {
                return make_scalar(env, FormulaValue::make_error("#REF!"), out);
            }
        }
        return eval_range(sheet_prefix, r0, c0, r1, c1, out);
    }

    // Boolean literal.
    if (sheet_prefix.empty() && eq_ascii(tok, "TRUE")) return make_scalar(env, FormulaValue::make_bool(true), out);
    if (sheet_prefix.empty() && eq_ascii(tok, "FALSE")) return make_scalar(env, FormulaValue::make_bool(false), out);

    // Defined name resolution with cycle tracking.
    Text dn_formula;
    bool is_cycle = false;
    auto entered = ctx.enter_defined_name(sheet_prefix.empty() ? current_sheet : sheet_prefix,
                                          tok, dn_formula, is_cycle);
    if (!entered) return std::unexpected(entered.error());
    if (is_cycle) return make_scalar(env, FormulaValue::make_error("#CYCLE!"), out);
    if (*entered) {
        struct NameGuard {
            FormulaContext& ctx;
            ~NameGuard() { ctx.leave_defined_name(); }
        } ng{ctx};
        FormulaParser sub{env, strings, ctx, current_sheet, strip_leading_eq(dn_formula), 0, limits};
        return sub.parse_expr(out);
    }
    return make_scalar(env, FormulaValue::make_error("#NAME?"), out);
}

class BaselineFormulaEngine final : public IFormulaEngine {
public:
    auto evaluate(Environment& env, SlabArena& strings, FormulaContext& ctx,
                  Text current_sheet, Text formula, FormulaEvalLimits& limits,
                  FormulaArrayValue& out) noexcept -> Expected<void> override {
        FormulaParser parser{env, strings, ctx, current_sheet, strip_leading_eq(formula), 0, limits};
        return parser.parse_expr(out);
    }

    auto shift_refs(Environment& env, Text formula, int32_t drow, int32_t dcol,
                    String& out) const noexcept -> Expected<void> override {
        out.clear();
        Writer w(env);
        std::size_t i = 0;
        while (i < formula.size()) {
            if (formula[i] == '"') {
                const std::size_t s = i++;
                while (i < formula.size()) {
                    if (formula[i] == '"') {
                        if (i + 1 < formula.size() && formula[i + 1] == '"') { i += 2; continue; }
                        ++i;
                        break;
                    }
                    ++i;
                }
                w << formula.substr(s, i - s);
                continue;
            }
            if (formula[i] == '\'') {
                const std::size_t s = i++;
                while (i < formula.size()) {
                    if (formula[i] == '\'') {
                        if (i + 1 < formula.size() && formula[i + 1] == '\'') { i += 2; continue; }
                        ++i;
                        break;
                    }
                    ++i;
                }
                w << formula.substr(s, i - s);
                continue;
            }
            if (formula[i] == '$' || is_alpha(formula[i])) {
                const std::size_t s = i;
                while (i < formula.size() && (is_ident_char(formula[i]) || formula[i] == '$')) ++i;
                const Text tok = formula.substr(s, i - s);
                const bool is_fn_or_sheet = (i < formula.size() && (formula[i] == '(' || formula[i] == '!'));
                uint32_t r0 = 0, c0 = 0;
                bool abs_r = false, abs_c = false;
                if (!is_fn_or_sheet && parse_a1_cell(tok, r0, c0, abs_r, abs_c)) {
                    const int64_t nr = static_cast<int64_t>(r0) + (abs_r ? 0 : drow);
                    const int64_t nc = static_cast<int64_t>(c0) + (abs_c ? 0 : dcol);
                    if (nr < 0 || nr >= max_rows || nc < 0 || nc >= max_cols) {
                        w << "#REF!";
                    } else {
                        if (abs_c) w << "$";
                        write_col_letters(w, static_cast<uint32_t>(nc));
                        if (abs_r) w << "$";
                        w << (static_cast<uint32_t>(nr) + 1);
                    }
                } else {
                    w << tok;
                }
                continue;
            }
            w << Text(&formula[i++], 1);
        }
        if (!w.good()) return budget;
        if (!out.append(w.text().data(), w.text().size())) return budget;
        return {};
    }

    auto a1_to_r1c1(Environment& env, Text formula, uint32_t base_row0, uint32_t base_col0,
                    String& out) const noexcept -> Expected<void> override {
        out.clear();
        Writer w(env);
        std::size_t i = 0;
        while (i < formula.size()) {
            if (formula[i] == '"' || formula[i] == '\'') {
                const char q = formula[i];
                const std::size_t s = i++;
                while (i < formula.size()) {
                    if (formula[i] == q) {
                        if (i + 1 < formula.size() && formula[i + 1] == q) { i += 2; continue; }
                        ++i;
                        break;
                    }
                    ++i;
                }
                w << formula.substr(s, i - s);
                continue;
            }
            if (formula[i] == '$' || is_alpha(formula[i])) {
                const std::size_t s = i;
                while (i < formula.size() && (is_ident_char(formula[i]) || formula[i] == '$')) ++i;
                const Text tok = formula.substr(s, i - s);
                const bool is_fn_or_sheet = (i < formula.size() && (formula[i] == '(' || formula[i] == '!'));
                uint32_t r0 = 0, c0 = 0;
                bool abs_r = false, abs_c = false;
                if (!is_fn_or_sheet && parse_a1_cell(tok, r0, c0, abs_r, abs_c)) {
                    w << "R";
                    if (abs_r) {
                        w << (r0 + 1);
                    } else {
                        const int64_t dr = static_cast<int64_t>(r0) - static_cast<int64_t>(base_row0);
                        if (dr != 0) w << "[" << dr << "]";
                    }
                    w << "C";
                    if (abs_c) {
                        w << (c0 + 1);
                    } else {
                        const int64_t dc = static_cast<int64_t>(c0) - static_cast<int64_t>(base_col0);
                        if (dc != 0) w << "[" << dc << "]";
                    }
                } else {
                    w << tok;
                }
                continue;
            }
            w << Text(&formula[i++], 1);
        }
        if (!w.good()) return budget;
        if (!out.append(w.text().data(), w.text().size())) return budget;
        return {};
    }

    auto r1c1_to_a1(Environment& env, Text formula, uint32_t base_row0, uint32_t base_col0,
                    String& out) const noexcept -> Expected<void> override {
        out.clear();
        Writer w(env);
        std::size_t i = 0;
        while (i < formula.size()) {
            if (formula[i] == '"' || formula[i] == '\'') {
                const char q = formula[i];
                const std::size_t s = i++;
                while (i < formula.size()) {
                    if (formula[i] == q) {
                        if (i + 1 < formula.size() && formula[i + 1] == q) { i += 2; continue; }
                        ++i;
                        break;
                    }
                    ++i;
                }
                w << formula.substr(s, i - s);
                continue;
            }
            if ((formula[i] == 'R' || formula[i] == 'r') && (i == 0 || !is_ident_char(formula[i - 1]))) {
                std::size_t p = i + 1;
                bool abs_r = false;
                int64_t r0 = static_cast<int64_t>(base_row0);
                bool valid = true;
                if (p < formula.size() && formula[p] == '[') {
                    ++p;
                    const std::size_t ns = p;
                    if (p < formula.size() && (formula[p] == '-' || formula[p] == '+')) ++p;
                    while (p < formula.size() && is_digit(formula[p])) ++p;
                    int64_t dr = 0;
                    auto [ep, ec] = std::from_chars(formula.data() + ns, formula.data() + p, dr);
                    if (ec != std::errc{} || ep != formula.data() + p || p >= formula.size() || formula[p] != ']') valid = false;
                    else { ++p; r0 += dr; }
                } else if (p < formula.size() && is_digit(formula[p])) {
                    const std::size_t ns = p;
                    while (p < formula.size() && is_digit(formula[p])) ++p;
                    unsigned rv = 0;
                    if (!number(formula.substr(ns, p - ns), rv) || rv == 0) valid = false;
                    else { abs_r = true; r0 = static_cast<int64_t>(rv - 1); }
                }
                if (valid && p < formula.size() && (formula[p] == 'C' || formula[p] == 'c')) {
                    ++p;
                    bool abs_c = false;
                    int64_t c0 = static_cast<int64_t>(base_col0);
                    if (p < formula.size() && formula[p] == '[') {
                        ++p;
                        const std::size_t ns = p;
                        if (p < formula.size() && (formula[p] == '-' || formula[p] == '+')) ++p;
                        while (p < formula.size() && is_digit(formula[p])) ++p;
                        int64_t dc = 0;
                        auto [ep, ec] = std::from_chars(formula.data() + ns, formula.data() + p, dc);
                        if (ec != std::errc{} || ep != formula.data() + p || p >= formula.size() || formula[p] != ']') valid = false;
                        else { ++p; c0 += dc; }
                    } else if (p < formula.size() && is_digit(formula[p])) {
                        const std::size_t ns = p;
                        while (p < formula.size() && is_digit(formula[p])) ++p;
                        unsigned cv = 0;
                        if (!number(formula.substr(ns, p - ns), cv) || cv == 0) valid = false;
                        else { abs_c = true; c0 = static_cast<int64_t>(cv - 1); }
                    }
                    if (valid && (p >= formula.size() || !is_ident_char(formula[p]))) {
                        if (r0 < 0 || r0 >= max_rows || c0 < 0 || c0 >= max_cols) {
                            w << "#REF!";
                        } else {
                            if (abs_c) w << "$";
                            write_col_letters(w, static_cast<uint32_t>(c0));
                            if (abs_r) w << "$";
                            w << (static_cast<uint32_t>(r0) + 1);
                        }
                        i = p;
                        continue;
                    }
                }
            }
            w << Text(&formula[i++], 1);
        }
        if (!w.good()) return budget;
        if (!out.append(w.text().data(), w.text().size())) return budget;
        return {};
    }

    auto extract_precedents(Environment& env, SlabArena& strings, Text formula,
                            Text default_sheet, Vec<FormulaRef>& out,
                            Vec<Text>& out_names) const noexcept -> Expected<void> override {
        const Text f = strip_leading_eq(formula);
        std::size_t i = 0;
        while (i < f.size()) {
            if (f[i] == '"') {
                ++i;
                while (i < f.size()) {
                    if (f[i] == '"') {
                        if (i + 1 < f.size() && f[i + 1] == '"') { i += 2; continue; }
                        ++i;
                        break;
                    }
                    ++i;
                }
                continue;
            }
            Text sheet_name;
            if (f[i] == '\'') {
                ++i;
                Writer sw(env);
                while (i < f.size()) {
                    if (f[i] == '\'') {
                        if (i + 1 < f.size() && f[i + 1] == '\'') { sw << "'"; i += 2; continue; }
                        ++i;
                        break;
                    }
                    sw << Text(&f[i++], 1);
                }
                if (i < f.size() && f[i] == '!') {
                    ++i;
                    if (!sw.good()) return budget;
                    auto sc = keep(strings, sw.text());
                    if (!sc) return std::unexpected(sc.error());
                    sheet_name = *sc;
                }
            }
            if (i < f.size() && (f[i] == '$' || is_alpha(f[i]) || f[i] == '_')) {
                const std::size_t s = i;
                while (i < f.size() && (is_ident_char(f[i]) || f[i] == '$')) ++i;
                Text tok = f.substr(s, i - s);
                if (sheet_name.empty() && i < f.size() && f[i] == '!') {
                    auto sc = keep(strings, tok);
                    if (!sc) return std::unexpected(sc.error());
                    sheet_name = *sc;
                    ++i;
                    const std::size_t rs = i;
                    while (i < f.size() && (is_ident_char(f[i]) || f[i] == '$')) ++i;
                    tok = f.substr(rs, i - rs);
                }
                if (sheet_name.empty() && i < f.size() && f[i] == '(') continue;
                uint32_t r0 = 0, c0 = 0;
                if (parse_a1_cell_simple(tok, r0, c0)) {
                    uint32_t r1 = r0, c1 = c0;
                    bool is_range = false;
                    if (i < f.size() && f[i] == ':') {
                        ++i;
                        const std::size_t rs = i;
                        while (i < f.size() && (is_ident_char(f[i]) || f[i] == '$')) ++i;
                        if (parse_a1_cell_simple(f.substr(rs, i - rs), r1, c1)) {
                            if (r0 > r1) std::swap(r0, r1);
                            if (c0 > c1) std::swap(c0, c1);
                            is_range = (r0 != r1 || c0 != c1);
                        }
                    }
                    FormulaRef ref{};
                    ref.sheet = sheet_name.empty() ? default_sheet : sheet_name;
                    ref.row0 = r0; ref.col0 = c0; ref.row1 = r1; ref.col1 = c1;
                    ref.is_range = is_range;
                    if (auto r = out.push(ref); !r) return std::unexpected(r.error());
                } else if (sheet_name.empty() && !eq_ascii(tok, "TRUE") && !eq_ascii(tok, "FALSE")) {
                    auto nc = keep(strings, tok);
                    if (!nc) return std::unexpected(nc.error());
                    if (auto r = out_names.push(*nc); !r) return std::unexpected(r.error());
                }
                continue;
            }
            ++i;
        }
        return {};
    }
};

} // namespace ox::sheet::formula

namespace ox::sheet {

auto baseline_formula_engine() noexcept -> IFormulaEngine& {
    static formula::BaselineFormulaEngine instance;
    return instance;
}

} // namespace ox::sheet
