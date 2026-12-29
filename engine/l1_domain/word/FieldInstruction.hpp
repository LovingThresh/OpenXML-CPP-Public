#pragma once

#include "ox/Engine.hpp"
#include <algorithm>

namespace ox::word {
constexpr char lower(char c) noexcept { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; }
constexpr bool equal(Text a, Text b) noexcept {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(),
        [](char x, char y) { return lower(x) == lower(y); });
}
// Views refer to the decoded instruction, before trimming. The target excludes
// its quotes so the same byte range works for attributes and split instrText.
struct FieldInstruction {
    Text raw{}, type{}, target{};
    bool numbered{}, external{};

    constexpr bool reference() const noexcept {
        return equal(type, "REF") || equal(type, "PAGEREF") || equal(type, "NOTEREF");
    }
    constexpr bool has_bookmark() const noexcept {
        return !target.empty() && (reference() || equal(type, "HYPERLINK"));
    }
    constexpr size_t target_begin() const noexcept {
        return target.empty() ? raw.size() : static_cast<size_t>(target.data() - raw.data());
    }
    constexpr Text before_target() const noexcept { return raw.substr(0, target_begin()); }
    constexpr Text after_target() const noexcept { return raw.substr(target_begin() + target.size()); }

    static constexpr Text spaces = " \t\r\n";
    static constexpr void skip_spaces(Text& s) noexcept {
        s.remove_prefix(std::min(s.size(), s.find_first_not_of(spaces)));
    }

    static constexpr Text argument(Text& s) noexcept {
        skip_spaces(s);
        if (s.empty() || s.front() == '\\') return {};
        if (s.front() == '"') {
            s.remove_prefix(1);
            for (size_t i = 0; i < s.size(); ++i) {
                if (s[i] == '\\' && i + 1 < s.size() && (s[i+1] == '"' || s[i+1] == '\\')) {
                    ++i;
                } else if (s[i] == '"') {
                    const Text value = s.substr(0, i);
                    s.remove_prefix(i + 1);
                    return value;
                }
            }
            s = {};
            return {};
        }
        const Text value = s.substr(0, s.find_first_of(" \t\r\n\\"));
        s.remove_prefix(value.size());
        return value;
    }

    // Advance over arguments, including quoted URLs and format strings.
    // Consume a complete switch token so e.g. \next never means \n.
    static constexpr char next_switch(Text& rest) noexcept {
        for (;;) {
            skip_spaces(rest);
            if (rest.empty()) return 0;
            if (rest.front() == '"') {
                argument(rest);
                continue;
            }
            if (rest.front() != '\\') {
                rest.remove_prefix(std::min(rest.size(), rest.find_first_of(spaces)));
                continue;
            }
            rest.remove_prefix(1);
            const auto sw = rest.substr(0, rest.find_first_of(" \t\r\n\\\""));
            rest.remove_prefix(sw.size());
            if (sw.size() == 1) return lower(sw.front());
        }
    }

    static constexpr FieldInstruction parse(Text raw) noexcept {
        FieldInstruction code{};
        code.raw = raw;
        Text rest = raw;
        skip_spaces(rest);
        code.type = rest.substr(0, rest.find_first_of(" \t\r\n\\"));
        rest.remove_prefix(code.type.size());
        if (code.reference() || equal(code.type, "SEQ")) code.target = argument(rest);
        if (equal(code.type, "REF")) {
            while (const char sw = next_switch(rest)) {
                if (sw == 'r' || sw == 'n' || sw == 'w') {
                    code.numbered = true;
                    break;
                }
            }
        } else if (equal(code.type, "HYPERLINK")) {
            // A location in another file can be retargeted explicitly, but
            // is independent of a bookmark renamed in the current story.
            skip_spaces(rest);
            code.external = !rest.empty() && rest.front() != '\\' && !rest.starts_with("\"\"");
            while (const char sw = next_switch(rest)) {
                if (sw == 'l') {
                    code.target = argument(rest);
                    break;
                }
            }
        }
        return code;
    }
};
} // namespace ox::word
