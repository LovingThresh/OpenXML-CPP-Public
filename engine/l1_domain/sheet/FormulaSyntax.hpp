#pragma once

/**
 * @file FormulaSyntax.hpp
 * @brief Shared lexical, A1 reference and numeric primitives for sheet formulas.
 */

#include "FormulaEngine.hpp"
#include "../XmlWriter.hpp"
#include <openxml/compat/Charconv.hpp>
#include <charconv>

namespace ox::sheet::formula {

inline bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        char ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<char>(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<char>(cb + ('a' - 'A'));
        if (ca != cb) return false;
    }
    return true;
}

inline bool is_alpha(char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}
inline bool is_digit(char c) noexcept {
    return c >= '0' && c <= '9';
}
inline bool is_ident_start(char c) noexcept {
    return is_alpha(c) || c == '_' || c == '\\' || static_cast<unsigned char>(c) >= 0x80u;
}
inline bool is_ident_char(char c) noexcept {
    return is_alpha(c) || is_digit(c) || c == '_' || c == '.' || c == '\\' ||
           static_cast<unsigned char>(c) >= 0x80u;
}

inline void write_col_letters(Writer& w, uint32_t col0) noexcept {
    char buf[4];
    unsigned len = 0;
    for (unsigned n = col0 + 1; n; n = (n - 1) / 26) {
        buf[len++] = static_cast<char>('A' + (n - 1) % 26);
    }
    while (len) w << Text(&buf[--len], 1);
}

inline void write_cell_ref(Writer& w, uint32_t row0, uint32_t col0) noexcept {
    write_col_letters(w, col0);
    w << (row0 + 1);
}

inline bool parse_col_letters(Text s, uint32_t& out_col0) noexcept {
    if (s.empty() || s.size() > 3) return false;
    unsigned col = 0;
    for (char c : s) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        if (c < 'A' || c > 'Z') return false;
        col = col * 26u + static_cast<unsigned>(c - 'A' + 1);
    }
    if (col == 0 || col > max_cols) return false;
    out_col0 = col - 1;
    return true;
}

inline bool parse_a1_cell(Text s, uint32_t& row0, uint32_t& col0, bool& abs_row, bool& abs_col) noexcept {
    std::size_t i = 0;
    abs_col = false;
    abs_row = false;
    if (i < s.size() && s[i] == '$') { abs_col = true; ++i; }
    const std::size_t col_s = i;
    while (i < s.size() && is_alpha(s[i])) ++i;
    if (i == col_s || i - col_s > 3) return false;
    const Text col_t = s.substr(col_s, i - col_s);
    if (i < s.size() && s[i] == '$') { abs_row = true; ++i; }
    const std::size_t row_s = i;
    while (i < s.size() && is_digit(s[i])) ++i;
    if (i == row_s || i != s.size()) return false;
    unsigned r1 = 0;
    if (!number(s.substr(row_s, i - row_s), r1) || r1 == 0 || r1 > max_rows) return false;
    if (!parse_col_letters(col_t, col0)) return false;
    row0 = r1 - 1;
    return true;
}

inline bool parse_a1_cell_simple(Text s, uint32_t& row0, uint32_t& col0) noexcept {
    bool ar = false, ac = false;
    return parse_a1_cell(s, row0, col0, ar, ac);
}

inline bool parse_double(Text s, double& out) noexcept {
    if (s.empty()) return false;
    auto [p, ec] = openxml::numeric::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc{} && p == s.data() + s.size();
}

inline Text strip_leading_eq(Text formula) noexcept {
    while (!formula.empty() && (formula.front() == ' ' || formula.front() == '\t')) formula.remove_prefix(1);
    if (!formula.empty() && formula.front() == '=') formula.remove_prefix(1);
    return formula;
}

} // namespace ox::sheet::formula
