/**
 * @file FormulaText.cpp
 * @brief SEARCH, SUBSTITUTE, TEXT and fallback to the extended function set.
 */

#include "FormulaParser.hpp"

#include <cstdio>
#include <cstring>

namespace ox::sheet::formula {

auto FormulaParser::eval_text_or_extended(Text fn_name, Vec<FormulaArrayValue>& args, FormulaArrayValue& out) noexcept -> Expected<void> {
    if (eq_ascii(fn_name, "SEARCH")) {
        if (args.size() < 2 || args.size() > 3) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        auto search_one = [&](const FormulaValue& needle_v, const FormulaValue& hay_v,
                              const FormulaValue* start_v, FormulaValue& fv) noexcept -> Expected<void> {
            if (needle_v.kind == FormulaValue::Kind::Error) { fv = needle_v; return {}; }
            if (hay_v.kind == FormulaValue::Kind::Error) { fv = hay_v; return {}; }
            auto nt = to_text(needle_v); if (!nt) return std::unexpected(nt.error());
            auto ht = to_text(hay_v); if (!ht) return std::unexpected(ht.error());
            int64_t start1 = 1;
            if (start_v && start_v->kind != FormulaValue::Kind::Blank) {
                if (start_v->kind == FormulaValue::Kind::Error) { fv = *start_v; return {}; }
                bool ok = false;
                const double sd = to_number(*start_v, ok);
                if (!ok || !double_to_i64_in_range(sd, 1, static_cast<int64_t>(utf8_codepoint_len(*ht)) + 1, start1)) {
                    fv = FormulaValue::make_error("#VALUE!");
                    return {};
                }
            }
            const Text needle = *nt;
            const Text hay = *ht;
            const std::size_t start_cp = static_cast<std::size_t>(start1 - 1);
            // Fast path: no wildcards -> case-insensitive UTF-8 substring search.
            if (!has_wildcard(needle)) {
                std::size_t cur_byte = 0;
                std::size_t cur_cp = 0;
                while (cur_cp < start_cp && cur_byte < hay.size()) {
                    cur_byte = utf8_next(hay, cur_byte);
                    ++cur_cp;
                }
                if (needle.empty()) {
                    fv = FormulaValue::make_number(static_cast<double>(start1));
                    return {};
                }
                for (std::size_t bi = cur_byte, cp = cur_cp; bi < hay.size(); bi = utf8_next(hay, bi), ++cp) {
                    if (hay.size() - bi < needle.size()) break;
                    bool matched = true;
                    std::size_t pi = 0, hi = bi;
                    while (pi < needle.size() && hi < hay.size()) {
                        const std::size_t pn = utf8_next(needle, pi);
                        const std::size_t hn = utf8_next(hay, hi);
                        if (!eq_ascii(needle.substr(pi, pn - pi), hay.substr(hi, hn - hi))) {
                            matched = false;
                            break;
                        }
                        pi = pn;
                        hi = hn;
                    }
                    if (matched && pi == needle.size()) {
                        fv = FormulaValue::make_number(static_cast<double>(cp + 1));
                        return {};
                    }
                }
                fv = FormulaValue::make_error("#VALUE!");
                return {};
            }
            // Wildcard prefix match at each starting codepoint.
            auto match_prefix = [&](std::size_t start_b) noexcept -> bool {
                std::size_t pi = 0, hi = start_b;
                std::size_t star_p = Text::npos, star_h = 0;
                for (;;) {
                    while (pi < needle.size() && needle[pi] == '*') {
                        star_p = pi++;
                        star_h = hi;
                    }
                    if (pi == needle.size()) return true;
                    if (hi >= hay.size()) return false;
                    if (needle[pi] == '~' && pi + 1 < needle.size()) {
                        ++pi;
                        const std::size_t pn = utf8_next(needle, pi);
                        const std::size_t hn = utf8_next(hay, hi);
                        if (eq_ascii(needle.substr(pi, pn - pi), hay.substr(hi, hn - hi))) {
                            pi = pn; hi = hn;
                        } else if (star_p != Text::npos) {
                            pi = star_p + 1;
                            star_h = utf8_next(hay, star_h);
                            hi = star_h;
                        } else return false;
                    } else if (needle[pi] == '?') {
                        ++pi;
                        hi = utf8_next(hay, hi);
                    } else {
                        const std::size_t pn = utf8_next(needle, pi);
                        const std::size_t hn = utf8_next(hay, hi);
                        if (eq_ascii(needle.substr(pi, pn - pi), hay.substr(hi, hn - hi))) {
                            pi = pn; hi = hn;
                        } else if (star_p != Text::npos) {
                            pi = star_p + 1;
                            star_h = utf8_next(hay, star_h);
                            hi = star_h;
                        } else return false;
                    }
                }
            };
            std::size_t cur_byte = 0, cur_cp = 0;
            while (cur_cp < start_cp && cur_byte < hay.size()) {
                cur_byte = utf8_next(hay, cur_byte);
                ++cur_cp;
            }
            for (std::size_t bi = cur_byte, cp = cur_cp; ; ++cp) {
                if (match_prefix(bi)) {
                    fv = FormulaValue::make_number(static_cast<double>(cp + 1));
                    return {};
                }
                if (bi >= hay.size()) break;
                bi = utf8_next(hay, bi);
            }
            fv = FormulaValue::make_error("#VALUE!");
            return {};
        };
        const bool has_start = (args.size() == 3 && !args[2].omitted);
        uint32_t out_r = (std::max)(args[0].rows, args[1].rows);
        uint32_t out_c = (std::max)(args[0].cols, args[1].cols);
        if (has_start) {
            out_r = (std::max)(out_r, args[2].rows);
            out_c = (std::max)(out_c, args[2].cols);
        }
        if (uint64_t(out_r) * uint64_t(out_c) > 65536u) return std::unexpected(InternalError::SecurityLimit);
        out.cells.clear();
        out.rows = out_r;
        out.cols = out_c;
        out.unknown_function = args[0].unknown_function || args[1].unknown_function || (has_start && args[2].unknown_function);
        out.omitted = false;
        if (auto res = out.cells.reserve(size_t(out_r) * size_t(out_c)); !res) return std::unexpected(res.error());
        for (uint32_t r = 0; r < out_r; ++r) {
            for (uint32_t c = 0; c < out_c; ++c) {
                if (auto st = step(); !st) return st;
                const bool ok0 = (args[0].rows == 1 || r < args[0].rows) && (args[0].cols == 1 || c < args[0].cols);
                const bool ok1 = (args[1].rows == 1 || r < args[1].rows) && (args[1].cols == 1 || c < args[1].cols);
                const bool ok2 = !has_start || ((args[2].rows == 1 || r < args[2].rows) && (args[2].cols == 1 || c < args[2].cols));
                FormulaValue fv{};
                if (!ok0 || !ok1 || !ok2) {
                    fv = FormulaValue::make_error("#N/A");
                } else {
                    const auto& v0 = args[0].cells[size_t(args[0].rows == 1 ? 0u : r) * args[0].cols + (args[0].cols == 1 ? 0u : c)];
                    const auto& v1 = args[1].cells[size_t(args[1].rows == 1 ? 0u : r) * args[1].cols + (args[1].cols == 1 ? 0u : c)];
                    const FormulaValue* pv2 = has_start ? &args[2].cells[size_t(args[2].rows == 1 ? 0u : r) * args[2].cols + (args[2].cols == 1 ? 0u : c)] : nullptr;
                    if (auto sr = search_one(v0, v1, pv2, fv); !sr) return sr;
                }
                if (auto pu = out.cells.push(fv); !pu) return std::unexpected(pu.error());
            }
        }
        return {};
    }
    if (eq_ascii(fn_name, "SUBSTITUTE")) {
        if (args.size() < 3 || args.size() > 4) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        }
        auto sub_one = [&](const FormulaValue& tv, const FormulaValue& ov, const FormulaValue& nv,
                           const FormulaValue* iv, FormulaValue& fv) noexcept -> Expected<void> {
            if (tv.kind == FormulaValue::Kind::Error) { fv = tv; return {}; }
            if (ov.kind == FormulaValue::Kind::Error) { fv = ov; return {}; }
            if (nv.kind == FormulaValue::Kind::Error) { fv = nv; return {}; }
            auto t = to_text(tv); if (!t) return std::unexpected(t.error());
            auto o = to_text(ov); if (!o) return std::unexpected(o.error());
            auto n = to_text(nv); if (!n) return std::unexpected(n.error());
            int64_t inst = 0;
            if (iv && iv->kind != FormulaValue::Kind::Blank) {
                if (iv->kind == FormulaValue::Kind::Error) { fv = *iv; return {}; }
                bool ok = false;
                const double id = to_number(*iv, ok);
                if (!ok || !std::isfinite(id) || std::trunc(id) < 1.0) {
                    fv = FormulaValue::make_error("#VALUE!");
                    return {};
                }
                inst = (std::trunc(id) > static_cast<double>(t->size() + 1)) ? static_cast<int64_t>(t->size() + 2) : static_cast<int64_t>(std::trunc(id));
            }
            if (o->empty()) { fv = FormulaValue::make_text(*t); return {}; }
            Writer w(env);
            std::size_t p = 0;
            int64_t occ = 0;
            while (p < t->size()) {
                const std::size_t hit = t->find(*o, p);
                if (hit == Text::npos) { w << t->substr(p); break; }
                ++occ;
                w << t->substr(p, hit - p);
                if (inst == 0 || occ == inst) {
                    w << *n;
                    p = hit + o->size();
                    if (inst != 0) { w << t->substr(p); break; }
                } else {
                    w << *o;
                    p = hit + o->size();
                }
            }
            if (!w.good()) return budget;
            auto res = keep(strings, w.text());
            if (!res) return std::unexpected(res.error());
            fv = FormulaValue::make_text(*res);
            return {};
        };
        const bool has_inst = (args.size() == 4 && !args[3].omitted);
        uint32_t out_r = (std::max)(args[0].rows, (std::max)(args[1].rows, args[2].rows));
        uint32_t out_c = (std::max)(args[0].cols, (std::max)(args[1].cols, args[2].cols));
        if (has_inst) {
            out_r = (std::max)(out_r, args[3].rows);
            out_c = (std::max)(out_c, args[3].cols);
        }
        if (uint64_t(out_r) * uint64_t(out_c) > 65536u) return std::unexpected(InternalError::SecurityLimit);
        out.cells.clear();
        out.rows = out_r;
        out.cols = out_c;
        out.unknown_function = args[0].unknown_function || args[1].unknown_function || args[2].unknown_function || (has_inst && args[3].unknown_function);
        out.omitted = false;
        if (auto res = out.cells.reserve(size_t(out_r) * size_t(out_c)); !res) return std::unexpected(res.error());
        for (uint32_t r = 0; r < out_r; ++r) {
            for (uint32_t c = 0; c < out_c; ++c) {
                const bool ok0 = (args[0].rows == 1 || r < args[0].rows) && (args[0].cols == 1 || c < args[0].cols);
                const bool ok1 = (args[1].rows == 1 || r < args[1].rows) && (args[1].cols == 1 || c < args[1].cols);
                const bool ok2 = (args[2].rows == 1 || r < args[2].rows) && (args[2].cols == 1 || c < args[2].cols);
                const bool ok3 = !has_inst || ((args[3].rows == 1 || r < args[3].rows) && (args[3].cols == 1 || c < args[3].cols));
                FormulaValue fv{};
                if (!ok0 || !ok1 || !ok2 || !ok3) {
                    fv = FormulaValue::make_error("#N/A");
                } else {
                    const auto& v0 = args[0].cells[size_t(args[0].rows == 1 ? 0u : r) * args[0].cols + (args[0].cols == 1 ? 0u : c)];
                    const auto& v1 = args[1].cells[size_t(args[1].rows == 1 ? 0u : r) * args[1].cols + (args[1].cols == 1 ? 0u : c)];
                    const auto& v2 = args[2].cells[size_t(args[2].rows == 1 ? 0u : r) * args[2].cols + (args[2].cols == 1 ? 0u : c)];
                    const FormulaValue* pv3 = has_inst ? &args[3].cells[size_t(args[3].rows == 1 ? 0u : r) * args[3].cols + (args[3].cols == 1 ? 0u : c)] : nullptr;
                    if (auto sr = sub_one(v0, v1, v2, pv3, fv); !sr) return sr;
                }
                if (auto pu = out.cells.push(fv); !pu) return std::unexpected(pu.error());
            }
        }
        return {};
    }
    if (eq_ascii(fn_name, "TEXT")) {
        if (args.size() != 2) return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
        const FormulaValue v0 = scalar_of(args[0]);
        const FormulaValue v1 = scalar_of(args[1]);
        if (v0.kind == FormulaValue::Kind::Error) return make_scalar(env, v0, out);
        if (v1.kind == FormulaValue::Kind::Error) return make_scalar(env, v1, out);
        auto fmt_t = to_text(v1);
        if (!fmt_t) return std::unexpected(fmt_t.error());
        const Text fmt = *fmt_t;
        if (fmt.empty()) return make_scalar(env, FormulaValue::make_text({}), out);

        // Split by unquoted ';' into up to 4 sections.
        Text secs[4];
        std::size_t n_sec = 0;
        std::size_t s_start = 0;
        bool in_q = false;
        for (std::size_t i = 0; i < fmt.size() && n_sec < 3; ++i) {
            const char ch = fmt[i];
            if (in_q) { if (ch == '"') in_q = false; continue; }
            if (ch == '\\' && i + 1 < fmt.size()) { ++i; continue; }
            if (ch == '"') { in_q = true; continue; }
            if (ch == ';') { secs[n_sec++] = fmt.substr(s_start, i - s_start); s_start = i + 1; }
        }
        secs[n_sec++] = fmt.substr(s_start);

        auto strip_brackets = [&](Text raw, String& dst) noexcept -> Expected<void> {
            dst.clear();
            bool q = false;
            for (std::size_t i = 0; i < raw.size(); ++i) {
                const char ch = raw[i];
                if (q) { if (!dst.append(&ch, 1)) return budget; if (ch == '"') q = false; continue; }
                if (ch == '\\' && i + 1 < raw.size()) {
                    if (!dst.append(&ch, 1) || !dst.append(&raw[i + 1], 1)) return budget;
                    ++i;
                    continue;
                }
                if (ch == '"') { q = true; if (!dst.append(&ch, 1)) return budget; continue; }
                if (ch == '[') {
                    const std::size_t close = raw.find(']', i + 1);
                    if (close != Text::npos) { i = close; continue; }
                }
                if (!dst.append(&ch, 1)) return budget;
            }
            return {};
        };

        if (v0.kind == FormulaValue::Kind::Bool) {
            return make_scalar(env, FormulaValue::make_text(v0.boolean ? Text("TRUE") : Text("FALSE")), out);
        }
        double num = 0.0;
        if (v0.kind == FormulaValue::Kind::Number) {
            num = v0.number;
        } else if (v0.kind == FormulaValue::Kind::Text) {
            if (!parse_double(v0.text, num)) {
                if (n_sec >= 4) {
                    String sec3(env.memory, Budget::staging);
                    if (auto r = strip_brackets(secs[3], sec3); !r) return r;
                    const Text s3(sec3.data(), sec3.size());
                    Writer w(env);
                    bool q = false;
                    for (std::size_t i = 0; i < s3.size(); ++i) {
                        const char ch = s3[i];
                        if (q) { if (ch == '"') q = false; else w << Text(&ch, 1); continue; }
                        if (ch == '\\' && i + 1 < s3.size()) { w << Text(&s3[++i], 1); continue; }
                        if (ch == '"') { q = true; continue; }
                        if (ch == '@') w << v0.text;
                        else w << Text(&ch, 1);
                    }
                    if (!w.good()) return budget;
                    auto kept = keep(strings, w.text());
                    if (!kept) return std::unexpected(kept.error());
                    return make_scalar(env, FormulaValue::make_text(*kept), out);
                }
                return make_scalar(env, v0, out);
            }
        }

        Text chosen = secs[0];
        bool explicit_neg = false;
        if (num < 0.0 && n_sec >= 2) { chosen = secs[1]; explicit_neg = true; }
        else if (num == 0.0 && n_sec >= 3) { chosen = secs[2]; }

        String clean_buf(env.memory, Budget::staging);
        if (auto r = strip_brackets(chosen, clean_buf); !r) return r;
        const Text sec(clean_buf.data(), clean_buf.size());

        // Check if date/time format.
        bool is_date = false;
        {
            bool q = false;
            for (std::size_t i = 0; i < sec.size(); ++i) {
                const char ch = sec[i];
                if (q) { if (ch == '"') q = false; continue; }
                if (ch == '\\' && i + 1 < sec.size()) { ++i; continue; }
                if (ch == '"') { q = true; continue; }
                const char lo = lower_ascii(ch);
                if (lo == 'y' || lo == 'm' || lo == 'd' || lo == 'h' || lo == 's') { is_date = true; break; }
            }
        }

        if (is_date) {
            if (!std::isfinite(num) || num < 0.0) {
                return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            }
            double day_floor = std::floor(num);
            long long secs_day = std::llround((num - day_floor) * 86400.0);
            if (secs_day >= 86400) { secs_day -= 86400; day_floor += 1.0; }
            int32_t yy = 0, mo = 0, dd = 0, wd1 = 1;
            if (!serial_to_ymd(day_floor, ctx.is_date1904(), yy, mo, dd) ||
                !serial_to_weekday(day_floor, ctx.is_date1904(), 1, wd1)) {
                return make_scalar(env, FormulaValue::make_error("#VALUE!"), out);
            }
            const int hour24 = static_cast<int>(secs_day / 3600);
            const int minute = static_cast<int>((secs_day % 3600) / 60);
            const int second = static_cast<int>(secs_day % 60);
            const int dow0 = (wd1 - 1) % 7;

            struct DTok { uint8_t kind; uint32_t count; Text lit; bool is_min; bool low_ap; };
            // kind: 0=lit, 1=y, 2=m, 3=d, 4=h, 5=s, 6=ampm, 7=ap
            Vec<DTok> toks(env.memory, Budget::staging);
            bool has_ampm = false;
            bool q = false;
            for (std::size_t i = 0; i < sec.size();) {
                const char ch = sec[i];
                if (q) {
                    if (ch == '"') { q = false; ++i; }
                    else { if (!toks.push({0, 0, sec.substr(i, 1), false, false})) return budget; ++i; }
                    continue;
                }
                if (ch == '\\' && i + 1 < sec.size()) {
                    if (!toks.push({0, 0, sec.substr(i + 1, 1), false, false})) return budget;
                    i += 2;
                    continue;
                }
                if (ch == '"') { q = true; ++i; continue; }
                if (sec.size() - i >= 5 && eq_ascii(sec.substr(i, 5), "AM/PM")) {
                    has_ampm = true;
                    if (!toks.push({6, 5, {}, false, sec[i] == 'a'})) return budget;
                    i += 5;
                    continue;
                }
                if (sec.size() - i >= 3 && eq_ascii(sec.substr(i, 3), "A/P")) {
                    has_ampm = true;
                    if (!toks.push({7, 3, {}, false, sec[i] == 'a'})) return budget;
                    i += 3;
                    continue;
                }
                const char lo = lower_ascii(ch);
                if (lo == 'y' || lo == 'm' || lo == 'd' || lo == 'h' || lo == 's') {
                    std::size_t j = i;
                    while (j < sec.size() && lower_ascii(sec[j]) == lo) ++j;
                    const uint8_t k = (lo == 'y') ? 1 : (lo == 'm') ? 2 : (lo == 'd') ? 3 : (lo == 'h') ? 4 : 5;
                    if (!toks.push({k, static_cast<uint32_t>(j - i), {}, false, false})) return budget;
                    i = j;
                    continue;
                }
                if (!toks.push({0, 0, sec.substr(i, 1), false, false})) return budget;
                ++i;
            }
            for (std::size_t i = 0; i < toks.size(); ++i) {
                if (toks[i].kind != 2 || toks[i].count > 2) continue;
                bool prev_h = false, next_s = false;
                for (std::size_t k = i; k > 0; --k) {
                    if (toks[k - 1].kind == 0) continue;
                    prev_h = (toks[k - 1].kind == 4);
                    break;
                }
                for (std::size_t k = i + 1; k < toks.size(); ++k) {
                    if (toks[k].kind == 0) continue;
                    next_s = (toks[k].kind == 5);
                    break;
                }
                if (prev_h || next_s) toks[i].is_min = true;
            }
            static constexpr Text kMonS[] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
            static constexpr Text kMonL[] = {"January","February","March","April","May","June","July","August","September","October","November","December"};
            static constexpr Text kDayS[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
            static constexpr Text kDayL[] = {"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
            Writer w(env);
            auto emit_pad = [&](int val, unsigned width) noexcept {
                char b[24];
                const int len = std::snprintf(b, sizeof(b), "%0*d", static_cast<int>(width), val);
                if (len > 0) w << Text(b, static_cast<std::size_t>(len));
            };
            const bool is_pm = hour24 >= 12;
            const int dh = has_ampm ? ((hour24 % 12 == 0) ? 12 : (hour24 % 12)) : hour24;
            for (std::size_t i = 0; i < toks.size(); ++i) {
                const auto& t = toks[i];
                if (t.kind == 0) w << t.lit;
                else if (t.kind == 1) emit_pad(t.count <= 2 ? (yy % 100) : yy, t.count <= 2 ? 2u : 4u);
                else if (t.kind == 2) {
                    if (t.is_min) emit_pad(minute, t.count >= 2 ? 2u : 1u);
                    else if (t.count == 1) emit_pad(mo, 1u);
                    else if (t.count == 2) emit_pad(mo, 2u);
                    else if (t.count == 3) w << kMonS[(mo >= 1 && mo <= 12) ? (mo - 1) : 0];
                    else w << kMonL[(mo >= 1 && mo <= 12) ? (mo - 1) : 0];
                } else if (t.kind == 3) {
                    if (t.count == 1) emit_pad(dd, 1u);
                    else if (t.count == 2) emit_pad(dd, 2u);
                    else if (t.count == 3) w << kDayS[dow0];
                    else w << kDayL[dow0];
                } else if (t.kind == 4) emit_pad(dh, t.count >= 2 ? 2u : 1u);
                else if (t.kind == 5) emit_pad(second, t.count >= 2 ? 2u : 1u);
                else if (t.kind == 6) w << (is_pm ? (t.low_ap ? "pm" : "PM") : (t.low_ap ? "am" : "AM"));
                else if (t.kind == 7) w << (is_pm ? (t.low_ap ? "p" : "P") : (t.low_ap ? "a" : "A"));
            }
            if (!w.good()) return budget;
            auto kept = keep(strings, w.text());
            if (!kept) return std::unexpected(kept.error());
            return make_scalar(env, FormulaValue::make_text(*kept), out);
        }

        if (eq_ascii(sec, "General") || sec == "@") {
            auto t = to_text(FormulaValue::make_number(num));
            if (!t) return std::unexpected(t.error());
            return make_scalar(env, FormulaValue::make_text(*t), out);
        }

        // Numeric / percentage / currency / scientific formatter.
        struct NPiece { bool is_lit; bool is_dot; char ch; };
        Vec<NPiece> pcs(env.memory, Budget::staging);
        int pct_cnt = 0;
        std::size_t dot_idx = Text::npos;
        std::size_t exp_idx = Text::npos;
        bool exp_upper = true, exp_plus = false;
        bool q = false;
        std::size_t si = 0;
        while (si < sec.size()) {
            const char ch = sec[si];
            if (q) {
                if (ch == '"') q = false;
                else if (!pcs.push({true, false, ch})) return budget;
                ++si;
                continue;
            }
            if (ch == '\\' && si + 1 < sec.size()) {
                if (!pcs.push({true, false, sec[si + 1]})) return budget;
                si += 2;
                continue;
            }
            if (ch == '"') { q = true; ++si; continue; }
            if (exp_idx == Text::npos && (ch == 'E' || ch == 'e') && si + 1 < sec.size() &&
                (sec[si + 1] == '+' || sec[si + 1] == '-')) {
                exp_idx = pcs.size();
                exp_upper = (ch == 'E');
                exp_plus = (sec[si + 1] == '+');
                si += 2;
                break;
            }
            if (ch == '%') { ++pct_cnt; if (!pcs.push({true, false, '%'})) return budget; }
            else if (ch == '.' && dot_idx == Text::npos) { dot_idx = pcs.size(); if (!pcs.push({false, true, '.'})) return budget; }
            else if (ch == '0' || ch == '#' || ch == '?' || ch == ',') { if (!pcs.push({false, false, ch})) return budget; }
            else { if (!pcs.push({true, false, ch})) return budget; }
            ++si;
        }
        int exp_min_d = 0;
        String exp_suf(env.memory, Budget::staging);
        if (exp_idx != Text::npos) {
            while (si < sec.size()) {
                const char ch = sec[si++];
                if (ch == '0') ++exp_min_d;
                else if (ch == '#' || ch == '?') {}
                else if (ch == '"') {
                    while (si < sec.size() && sec[si] != '"') { if (!exp_suf.append(&sec[si++], 1)) return budget; }
                    if (si < sec.size()) ++si;
                } else if (ch == '\\' && si < sec.size()) {
                    if (!exp_suf.append(&sec[si++], 1)) return budget;
                } else {
                    if (!exp_suf.append(&ch, 1)) return budget;
                }
            }
        }
        const std::size_t int_end = (dot_idx != Text::npos) ? dot_idx : pcs.size();
        bool has_group = false, seen_d_after_c = false;
        int trail_commas = 0;
        for (std::size_t i = int_end; i > 0; --i) {
            const auto& pc = pcs[i - 1];
            if (pc.is_lit) continue;
            if (pc.ch == ',') { if (!seen_d_after_c) ++trail_commas; else has_group = true; }
            else if (pc.ch == '0' || pc.ch == '#' || pc.ch == '?') seen_d_after_c = true;
        }
        std::size_t last_slot = Text::npos;
        for (std::size_t i = 0; i < pcs.size(); ++i) {
            if (!pcs[i].is_lit && !pcs[i].is_dot && (pcs[i].ch == '0' || pcs[i].ch == '#' || pcs[i].ch == '?')) last_slot = i;
        }
        if (last_slot == Text::npos) {
            Writer w(env);
            for (std::size_t i = 0; i < pcs.size(); ++i) {
                if (pcs[i].is_lit || pcs[i].is_dot) w << Text(&pcs[i].ch, 1);
            }
            if (!w.good()) return budget;
            auto kept = keep(strings, w.text());
            if (!kept) return std::unexpected(kept.error());
            return make_scalar(env, FormulaValue::make_text(*kept), out);
        }
        String int_pat(env.memory, Budget::staging);
        String frac_pat(env.memory, Budget::staging);
        String pre_lit(env.memory, Budget::staging);
        String mid_lit(env.memory, Budget::staging);
        String suf_lit(env.memory, Budget::staging);
        bool saw_int = false;
        for (std::size_t i = 0; i < int_end; ++i) {
            const auto& pc = pcs[i];
            if (!pc.is_lit && (pc.ch == '0' || pc.ch == '#' || pc.ch == '?')) {
                saw_int = true;
                if (!int_pat.append(&pc.ch, 1)) return budget;
            } else if (pc.is_lit) {
                String& dst = !saw_int ? pre_lit : (i > last_slot ? suf_lit : mid_lit);
                if (!dst.append(&pc.ch, 1)) return budget;
            }
        }
        if (dot_idx != Text::npos) {
            for (std::size_t i = dot_idx + 1; i < pcs.size(); ++i) {
                const auto& pc = pcs[i];
                if (!pc.is_lit && (pc.ch == '0' || pc.ch == '#' || pc.ch == '?')) {
                    if (!frac_pat.append(&pc.ch, 1)) return budget;
                } else if (pc.is_lit) {
                    if (!suf_lit.append(&pc.ch, 1)) return budget;
                }
            }
        }
        const bool neg = num < 0.0;
        double mag = std::fabs(num);
        for (int k = 0; k < pct_cnt; ++k) mag *= 100.0;
        for (int k = 0; k < trail_commas; ++k) mag /= 1000.0;
        if (!std::isfinite(mag)) return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
        int sci_exp = 0;
        if (exp_idx != Text::npos && mag > 0.0) {
            sci_exp = static_cast<int>(std::floor(std::log10(mag)));
            mag /= std::pow(10.0, static_cast<double>(sci_exp));
            if (mag >= 10.0) { mag /= 10.0; ++sci_exp; }
            else if (mag < 1.0) { mag *= 10.0; --sci_exp; }
        }
        // Exact shortest decimal conversion + half-away-from-zero rounding.
        char raw[64];
        auto [raw_end, raw_ec] = std::to_chars(raw, raw + sizeof(raw), mag, std::chars_format::scientific);
        if (raw_ec != std::errc{}) return make_scalar(env, FormulaValue::make_error("#NUM!"), out);
        char sig[64];
        int sig_len = 0, exp10 = 0;
        const char* rp = raw;
        while (rp < raw_end && *rp != 'e' && *rp != 'E') {
            if (*rp >= '0' && *rp <= '9' && sig_len < 62) sig[sig_len++] = *rp;
            ++rp;
        }
        if (rp < raw_end && (*rp == 'e' || *rp == 'E')) {
            ++rp;
            if (rp < raw_end && *rp == '+') ++rp;
            (void)std::from_chars(rp, raw_end, exp10);
        }
        const int fd = static_cast<int>(frac_pat.size());
        const int keep_n = exp10 + fd + 1;
        int r_exp = exp10;
        if (keep_n < 0) { sig[0] = '0'; sig_len = 1; r_exp = 0; }
        else if (keep_n == 0) {
            if (sig_len > 0 && sig[0] >= '5') { sig[0] = '1'; sig_len = 1; r_exp = exp10 + 1; }
            else { sig[0] = '0'; sig_len = 1; r_exp = 0; }
        } else if (keep_n < sig_len) {
            const bool up = sig[keep_n] >= '5';
            sig_len = keep_n;
            if (up) {
                int carry = 1;
                for (int i = sig_len - 1; i >= 0 && carry; --i) {
                    const int d = (sig[i] - '0') + carry;
                    if (d == 10) sig[i] = '0';
                    else { sig[i] = static_cast<char>('0' + d); carry = 0; }
                }
                if (carry) {
                    for (int i = sig_len; i > 0; --i) sig[i] = sig[i - 1];
                    sig[0] = '1';
                    ++sig_len;
                    ++r_exp;
                }
            }
        }
        bool all_z = true;
        for (int i = 0; i < sig_len; ++i) if (sig[i] != '0') { all_z = false; break; }
        String int_d(env.memory, Budget::staging);
        String frac_d(env.memory, Budget::staging);
        if (all_z) {
            if (!int_d.append("0", 1)) return budget;
            for (int i = 0; i < fd; ++i) if (!frac_d.append("0", 1)) return budget;
        } else {
            const int int_len = r_exp + 1;
            if (int_len <= 0) {
                if (!int_d.append("0", 1)) return budget;
                for (int i = 0; i < -int_len && static_cast<int>(frac_d.size()) < fd; ++i) {
                    if (!frac_d.append("0", 1)) return budget;
                }
                for (int i = 0; i < sig_len && static_cast<int>(frac_d.size()) < fd; ++i) {
                    if (!frac_d.append(&sig[i], 1)) return budget;
                }
            } else {
                for (int i = 0; i < int_len; ++i) {
                    const char ch = (i < sig_len) ? sig[i] : '0';
                    if (!int_d.append(&ch, 1)) return budget;
                }
                for (int i = int_len; static_cast<int>(frac_d.size()) < fd; ++i) {
                    const char ch = (i < sig_len) ? sig[i] : '0';
                    if (!frac_d.append(&ch, 1)) return budget;
                }
            }
            while (static_cast<int>(frac_d.size()) < fd) { if (!frac_d.append("0", 1)) return budget; }
        }
        if (exp_idx != Text::npos && int_d.size() > 1) {
            ++sci_exp;
            if (frac_d.size() > 0) {
                String nf(env.memory, Budget::staging);
                if (!nf.append(&int_d.data()[int_d.size() - 1], 1) || !nf.append(frac_d.data(), frac_d.size() - 1)) return budget;
                frac_d = std::move(nf);
            }
            int_d.truncate(int_d.size() - 1);
        }
        if (Text(int_d.data(), int_d.size()) == "0") {
            bool any_z = false;
            for (std::size_t i = 0; i < int_pat.size(); ++i) {
                if (int_pat.data()[i] == '0' || int_pat.data()[i] == '?') { any_z = true; break; }
            }
            if (!any_z) int_d.clear();
        }
        if (int_d.size() < int_pat.size()) {
            String padded(env.memory, Budget::staging);
            const std::size_t need = int_pat.size() - int_d.size();
            for (std::size_t i = 0; i < need; ++i) {
                const char sl = int_pat.data()[i];
                if (sl == '0') { if (!padded.append("0", 1)) return budget; }
                else if (sl == '?') { if (!padded.append(" ", 1)) return budget; }
            }
            if (!padded.append(int_d.data(), int_d.size())) return budget;
            int_d = std::move(padded);
        }
        Writer w(env);
        if (neg && !explicit_neg) w << "-";
        w << Text(pre_lit.data(), pre_lit.size());
        if (has_group && int_d.size() > 0) {
            std::size_t total_d = 0;
            for (std::size_t i = 0; i < int_d.size(); ++i) {
                if (int_d.data()[i] >= '0' && int_d.data()[i] <= '9') ++total_d;
            }
            std::size_t seen_d = 0;
            for (std::size_t i = 0; i < int_d.size(); ++i) {
                const char ch = int_d.data()[i];
                if (ch >= '0' && ch <= '9') {
                    if (seen_d > 0 && ((total_d - seen_d) % 3) == 0) w << ",";
                    ++seen_d;
                }
                w << Text(&ch, 1);
            }
        } else {
            w << Text(int_d.data(), int_d.size());
        }
        w << Text(mid_lit.data(), mid_lit.size());
        // Trim trailing '#'/'?' fractional zeros.
        std::size_t f_len = frac_d.size();
        while (f_len > 0 && frac_d.data()[f_len - 1] == '0') {
            const char sl = frac_pat.data()[f_len - 1];
            if (sl == '#') --f_len;
            else if (sl == '?') { frac_d.data()[f_len - 1] = ' '; break; }
            else break;
        }
        if (dot_idx != Text::npos && (f_len > 0 || frac_pat.size() > 0)) {
            bool any_fz = false;
            for (std::size_t i = 0; i < frac_pat.size(); ++i) {
                if (frac_pat.data()[i] == '0') { any_fz = true; break; }
            }
            if (f_len > 0 || any_fz) {
                w << "." << Text(frac_d.data(), f_len);
            }
        }
        if (exp_idx != Text::npos) {
            w << (exp_upper ? "E" : "e");
            if (sci_exp < 0) w << "-";
            else if (exp_plus) w << "+";
            char eb[24];
            const int el = std::snprintf(eb, sizeof(eb), "%0*d", exp_min_d > 0 ? exp_min_d : 1, std::abs(sci_exp));
            if (el > 0) w << Text(eb, static_cast<std::size_t>(el));
            w << Text(exp_suf.data(), exp_suf.size());
        } else {
            w << Text(suf_lit.data(), suf_lit.size());
        }
        if (!w.good()) return budget;
        auto kept = keep(strings, w.text());
        if (!kept) return std::unexpected(kept.error());
        return make_scalar(env, FormulaValue::make_text(*kept), out);
    }
    {
        detail::ExtendedEvalState ext{env, strings, ctx, limits};
        bool handled = false;
        if (auto r = detail::eval_extended_function(ext, fn_name, args, out, handled); !r) return r;
        if (handled) return {};
    }
    return make_scalar(env, FormulaValue::make_error("#NAME?"), out, true);
}

} // namespace ox::sheet::formula
