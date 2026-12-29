/// @file Pattern.cpp
/// @brief Linear-time Thompson NFA / PikeVM regular expression engine.

#include "ox/Pattern.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <new>
#include <utility>

namespace ox {
namespace {

constexpr std::uint32_t kNoTarget = std::numeric_limits<std::uint32_t>::max();
constexpr std::uint32_t kPatchAltEnd = kNoTarget - 1u;
constexpr std::size_t kMaxSlots = PatternMatch::kMaxGroups * 2u;

struct LocalAlloc {
    EnvAllocator* env = nullptr;
    Budget budget = Budget::decompress;
    std::size_t used = 0;
    std::size_t limit = 4u << 20;

    auto allocate(std::size_t bytes) noexcept -> Expected<void*> {
        if (!bytes) return nullptr;
        if (env) return env->allocate(budget, bytes);
        if (bytes > limit || used > limit - bytes) {
            return std::unexpected(InternalError::BudgetExceeded);
        }
        void* p = std::malloc(bytes);
        if (!p) return std::unexpected(InternalError::BudgetExceeded);
        used += bytes;
        return p;
    }

    void release(void* p, std::size_t bytes) noexcept {
        if (!p) return;
        if (env) {
            env->release(budget, p, bytes);
        } else {
            std::free(p);
            used -= bytes;
        }
    }
};

template<class T>
class Buf {
    static_assert(std::is_trivially_copyable_v<T>);
    LocalAlloc* alloc_ = nullptr;
    T* data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t cap_ = 0;

public:
    explicit Buf(LocalAlloc& a) noexcept : alloc_(&a) {}
    Buf(const Buf&) = delete;
    auto operator=(const Buf&) -> Buf& = delete;
    Buf(Buf&& o) noexcept
        : alloc_(o.alloc_),
          data_(std::exchange(o.data_, nullptr)),
          size_(std::exchange(o.size_, 0)),
          cap_(std::exchange(o.cap_, 0)) {}
    ~Buf() {
        if (alloc_ && data_) alloc_->release(data_, cap_ * sizeof(T));
    }

    [[nodiscard]] auto size() const noexcept -> std::size_t { return size_; }
    [[nodiscard]] auto empty() const noexcept -> bool { return size_ == 0; }
    [[nodiscard]] auto data() noexcept -> T* { return data_; }
    [[nodiscard]] auto data() const noexcept -> const T* { return data_; }
    auto operator[](std::size_t i) noexcept -> T& { return data_[i]; }
    auto operator[](std::size_t i) const noexcept -> const T& { return data_[i]; }
    auto back() noexcept -> T& { return data_[size_ - 1]; }
    void pop_back() noexcept { --size_; }
    void clear() noexcept { size_ = 0; }
    void truncate(std::size_t n) noexcept {
        if (n < size_) size_ = n;
    }

    auto reserve(std::size_t want) noexcept -> Expected<void> {
        if (want <= cap_) return {};
        if (want > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
            return std::unexpected(InternalError::BudgetExceeded);
        }
        std::size_t next_cap = cap_ ? cap_ : 16u;
        while (next_cap < want) {
            if (next_cap > (std::numeric_limits<std::size_t>::max() / sizeof(T)) / 2u) {
                next_cap = want;
                break;
            }
            next_cap *= 2u;
        }
        auto mem = alloc_->allocate(next_cap * sizeof(T));
        if (!mem) return std::unexpected(mem.error());
        auto* fresh = static_cast<T*>(*mem);
        if (size_) std::memcpy(fresh, data_, size_ * sizeof(T));
        alloc_->release(data_, cap_ * sizeof(T));
        data_ = fresh;
        cap_ = next_cap;
        return {};
    }

    auto push(const T& v) noexcept -> Expected<void> {
        if (size_ == cap_) {
            if (auto r = reserve(size_ + 1); !r) return r;
        }
        data_[size_++] = v;
        return {};
    }

    auto resize(std::size_t n, const T& fill = T{}) noexcept -> Expected<void> {
        if (n > cap_) {
            if (auto r = reserve(n); !r) return r;
        }
        for (std::size_t i = size_; i < n; ++i) data_[i] = fill;
        size_ = n;
        return {};
    }

    void swap_with(Buf& other) noexcept {
        std::swap(data_, other.data_);
        std::swap(size_, other.size_);
        std::swap(cap_, other.cap_);
    }
};

struct Codepoint {
    char32_t cp = 0;
    std::size_t len = 0;
};

inline auto decode_utf8(std::string_view s, std::size_t pos) noexcept -> Codepoint {
    if (pos >= s.size()) return {0, 0};
    const auto b0 = static_cast<unsigned char>(s[pos]);
    if (b0 < 0x80u) return {b0, 1};
    if ((b0 & 0xE0u) == 0xC0u && pos + 1 < s.size()) {
        const auto b1 = static_cast<unsigned char>(s[pos + 1]);
        if ((b1 & 0xC0u) == 0x80u) {
            const char32_t cp = (char32_t(b0 & 0x1Fu) << 6) | char32_t(b1 & 0x3Fu);
            if (cp >= 0x80u) return {cp, 2};
        }
    } else if ((b0 & 0xF0u) == 0xE0u && pos + 2 < s.size()) {
        const auto b1 = static_cast<unsigned char>(s[pos + 1]);
        const auto b2 = static_cast<unsigned char>(s[pos + 2]);
        if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u) {
            const char32_t cp = (char32_t(b0 & 0x0Fu) << 12) |
                                (char32_t(b1 & 0x3Fu) << 6) |
                                char32_t(b2 & 0x3Fu);
            if (cp >= 0x800u && !(cp >= 0xD800u && cp <= 0xDFFFu)) return {cp, 3};
        }
    } else if ((b0 & 0xF8u) == 0xF0u && pos + 3 < s.size()) {
        const auto b1 = static_cast<unsigned char>(s[pos + 1]);
        const auto b2 = static_cast<unsigned char>(s[pos + 2]);
        const auto b3 = static_cast<unsigned char>(s[pos + 3]);
        if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u && (b3 & 0xC0u) == 0x80u) {
            const char32_t cp = (char32_t(b0 & 0x07u) << 18) |
                                (char32_t(b1 & 0x3Fu) << 12) |
                                (char32_t(b2 & 0x3Fu) << 6) |
                                char32_t(b3 & 0x3Fu);
            if (cp >= 0x10000u && cp <= 0x10FFFFu) return {cp, 4};
        }
    }
    return {0xFFFDu, 1};
}

inline auto fold_ascii(char32_t cp) noexcept -> char32_t {
    if (cp >= U'A' && cp <= U'Z') return cp + (U'a' - U'A');
    return cp;
}

inline auto flip_ascii_case(char32_t cp) noexcept -> char32_t {
    if (cp >= U'A' && cp <= U'Z') return cp + (U'a' - U'A');
    if (cp >= U'a' && cp <= U'z') return cp - (U'a' - U'A');
    return cp;
}

inline bool is_word_byte(unsigned char c) noexcept {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

inline bool is_word_boundary(std::string_view text, std::size_t pos) noexcept {
    const bool left = pos > 0 && is_word_byte(static_cast<unsigned char>(text[pos - 1]));
    const bool right = pos < text.size() && is_word_byte(static_cast<unsigned char>(text[pos]));
    return left != right;
}

inline int hex_digit(char c) noexcept {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

enum class Op : std::uint8_t {
    Char,
    Any,
    Class,
    AnchorStart,
    AnchorEnd,
    WordBound,
    NotWordBound,
    Split,
    Jump,
    Save,
    Match
};

struct Inst {
    Op op = Op::Match;
    std::uint32_t data = 0;
    std::uint32_t out = kNoTarget;
    std::uint32_t out1 = kNoTarget;
};

struct Range {
    char32_t lo = 0;
    char32_t hi = 0;
};

struct CharClass {
    std::uint32_t range_begin = 0;
    std::uint32_t range_count = 0;
    bool negated = false;
};

struct PikeWorkspace;

} // namespace

struct Pattern::Program {
    std::uint32_t inst_count = 0;
    std::uint32_t class_count = 0;
    std::uint32_t range_count = 0;
    std::uint32_t group_count = 1;
    bool ignore_case = false;
    bool dot_all = false;
    bool multiline = false;

    auto insts() const noexcept -> const Inst* {
        return reinterpret_cast<const Inst*>(reinterpret_cast<const std::byte*>(this) + sizeof(Program));
    }
    auto insts_mut() noexcept -> Inst* {
        return reinterpret_cast<Inst*>(reinterpret_cast<std::byte*>(this) + sizeof(Program));
    }
    auto classes() const noexcept -> const CharClass* {
        return reinterpret_cast<const CharClass*>(insts() + inst_count);
    }
    auto classes_mut() noexcept -> CharClass* {
        return reinterpret_cast<CharClass*>(insts_mut() + inst_count);
    }
    auto ranges() const noexcept -> const Range* {
        return reinterpret_cast<const Range*>(classes() + class_count);
    }
    auto ranges_mut() noexcept -> Range* {
        return reinterpret_cast<Range*>(classes_mut() + class_count);
    }

    static auto alloc_bytes(std::uint32_t ic, std::uint32_t cc, std::uint32_t rc) noexcept -> std::size_t {
        return sizeof(Program) + std::size_t(ic) * sizeof(Inst) +
               std::size_t(cc) * sizeof(CharClass) + std::size_t(rc) * sizeof(Range);
    }

    bool match_class(std::uint32_t idx, char32_t cp) const noexcept {
        const auto& cls = classes()[idx];
        const auto* r = ranges() + cls.range_begin;
        bool hit = false;
        const char32_t alt = ignore_case ? flip_ascii_case(cp) : cp;
        for (std::uint32_t i = 0; i < cls.range_count; ++i) {
            if ((cp >= r[i].lo && cp <= r[i].hi) || (alt != cp && alt >= r[i].lo && alt <= r[i].hi)) {
                hit = true;
                break;
            }
        }
        return cls.negated ? !hit : hit;
    }

    bool match_atom(const Inst& in, char32_t cp) const noexcept {
        switch (in.op) {
        case Op::Char:
            return (ignore_case ? fold_ascii(cp) : cp) == static_cast<char32_t>(in.data);
        case Op::Any:
            return dot_all || cp != U'\n';
        case Op::Class:
            return match_class(in.data, cp);
        default:
            return false;
        }
    }

    auto run_full_match(std::string_view text, const PatternLimits& limits,
                        LocalAlloc& alloc, std::uint64_t* steps_out) const noexcept -> Expected<bool>;

    auto run_pike_search(std::string_view text, std::size_t from,
                         const PatternLimits& limits, PikeWorkspace& ws,
                         bool use_dead, std::uint64_t& steps_budget_used) const noexcept -> Expected<PatternMatch>;
};

namespace {

auto append_shorthand_ranges(Buf<Range>& out, char kind) noexcept -> Expected<void> {
    auto push = [&](char32_t lo, char32_t hi) noexcept { return out.push(Range{lo, hi}); };
    switch (kind) {
    case 'd':
        return push(U'0', U'9');
    case 'D':
        if (auto r = push(0, U'0' - 1); !r) return r;
        return push(U'9' + 1, 0x10FFFFu);
    case 'w':
        if (auto r = push(U'0', U'9'); !r) return r;
        if (auto r = push(U'A', U'Z'); !r) return r;
        if (auto r = push(U'_', U'_'); !r) return r;
        return push(U'a', U'z');
    case 'W':
        if (auto r = push(0, U'0' - 1); !r) return r;
        if (auto r = push(U'9' + 1, U'A' - 1); !r) return r;
        if (auto r = push(U'Z' + 1, U'_' - 1); !r) return r;
        if (auto r = push(U'_' + 1, U'a' - 1); !r) return r;
        return push(U'z' + 1, 0x10FFFFu);
    case 's':
        if (auto r = push(0x09u, 0x0Du); !r) return r;
        return push(U' ', U' ');
    case 'S':
        if (auto r = push(0, 0x08u); !r) return r;
        if (auto r = push(0x0Eu, U' ' - 1); !r) return r;
        return push(U' ' + 1, 0x10FFFFu);
    default:
        return std::unexpected(InternalError::InvalidArgument);
    }
}

auto parse_escape_char(std::string_view expr, std::size_t& pos, bool in_class,
                       char32_t& cp_out, char& shorthand_out) noexcept -> Expected<void> {
    shorthand_out = 0;
    if (pos >= expr.size()) return std::unexpected(InternalError::InvalidArgument);
    const char c = expr[pos];
    if (c == 'd' || c == 'D' || c == 'w' || c == 'W' || c == 's' || c == 'S') {
        ++pos;
        shorthand_out = c;
        return {};
    }
    if (!in_class && (c == 'b' || c == 'B')) {
        ++pos;
        shorthand_out = c;
        return {};
    }
    if (!in_class && c >= '1' && c <= '9') {
        // Backreferences are incompatible with linear-time NFA guarantees.
        return std::unexpected(InternalError::InvalidArgument);
    }
    switch (c) {
    case 'n': ++pos; cp_out = U'\n'; return {};
    case 'r': ++pos; cp_out = U'\r'; return {};
    case 't': ++pos; cp_out = U'\t'; return {};
    case 'f': ++pos; cp_out = U'\f'; return {};
    case 'v': ++pos; cp_out = U'\v'; return {};
    case '0': ++pos; cp_out = U'\0'; return {};
    case 'x': {
        if (pos + 2 >= expr.size()) return std::unexpected(InternalError::InvalidArgument);
        const int h1 = hex_digit(expr[pos + 1]);
        const int h2 = hex_digit(expr[pos + 2]);
        if (h1 < 0 || h2 < 0) return std::unexpected(InternalError::InvalidArgument);
        pos += 3;
        cp_out = static_cast<char32_t>((h1 << 4) | h2);
        return {};
    }
    case 'u': {
        if (pos + 4 >= expr.size()) return std::unexpected(InternalError::InvalidArgument);
        char32_t v = 0;
        for (int i = 1; i <= 4; ++i) {
            const int h = hex_digit(expr[pos + i]);
            if (h < 0) return std::unexpected(InternalError::InvalidArgument);
            v = (v << 4) | static_cast<char32_t>(h);
        }
        pos += 5;
        cp_out = v;
        return {};
    }
    default: {
        const auto d = decode_utf8(expr, pos);
        pos += d.len;
        cp_out = d.cp;
        return {};
    }
    }
}

struct GroupFrame {
    std::uint32_t group_start = 0;
    std::uint32_t body_start = 0;
    std::uint32_t capture_idx = kNoTarget;
    std::uint32_t branch_list_begin = 0;
    std::uint32_t branch_count = 0;
    std::uint32_t last_atom_begin = kNoTarget;
    std::uint32_t last_atom_end = kNoTarget;
    bool atom_quantified = false;
};

inline void shift_target(std::uint32_t& t, std::uint32_t min_target, std::uint32_t delta) noexcept {
    if (t != kNoTarget && t != kPatchAltEnd && t >= min_target) {
        t += delta;
    }
}

// Shift instructions in [from, size) right by `delta`, adjusting internal targets.
auto shift_tail(Buf<Inst>& insts, std::uint32_t from, std::uint32_t delta,
                std::uint32_t max_states) noexcept -> Expected<void> {
    if (!delta) return {};
    const std::size_t old_size = insts.size();
    if (old_size + delta > max_states) return std::unexpected(InternalError::SecurityLimit);
    if (auto r = insts.resize(old_size + delta); !r) return r;
    for (std::size_t i = old_size; i > from; --i) {
        Inst in = insts[i - 1];
        shift_target(in.out, from, delta);
        shift_target(in.out1, from, delta);
        insts[i - 1 + delta] = in;
    }
    return {};
}

// Clone contiguous fragment [src_begin, src_end) to the end of `insts`.
auto clone_fragment(Buf<Inst>& insts, std::uint32_t src_begin, std::uint32_t src_end,
                    std::uint32_t max_states) noexcept -> Expected<std::uint32_t> {
    const std::uint32_t len = src_end - src_begin;
    const std::uint32_t dst_begin = static_cast<std::uint32_t>(insts.size());
    if (std::size_t(dst_begin) + len > max_states) {
        return std::unexpected(InternalError::SecurityLimit);
    }
    if (auto r = insts.reserve(dst_begin + len); !r) return std::unexpected(r.error());
    const std::uint32_t delta = dst_begin - src_begin;
    for (std::uint32_t i = 0; i < len; ++i) {
        Inst in = insts[src_begin + i];
        shift_target(in.out, src_begin, delta);
        shift_target(in.out1, src_begin, delta);
        if (auto r = insts.push(in); !r) return std::unexpected(r.error());
    }
    return dst_begin;
}

auto close_alternation(Buf<Inst>& insts, Buf<std::uint32_t>& branches,
                       GroupFrame& frame, std::uint32_t max_states) noexcept -> Expected<void> {
    if (frame.branch_count <= 1) {
        branches.truncate(frame.branch_list_begin);
        return {};
    }
    const std::uint32_t k = frame.branch_count;
    const std::uint32_t shift = k - 1u;
    if (auto r = shift_tail(insts, frame.body_start, shift, max_states); !r) return r;
    const std::uint32_t new_end = static_cast<std::uint32_t>(insts.size());
    for (std::uint32_t i = frame.body_start + shift; i < new_end; ++i) {
        if (insts[i].out == kPatchAltEnd) insts[i].out = new_end;
        if (insts[i].out1 == kPatchAltEnd) insts[i].out1 = new_end;
    }
    for (std::uint32_t i = 0; i < k - 1u; ++i) {
        const std::uint32_t b_start = branches[frame.branch_list_begin + i] + shift;
        const std::uint32_t next_alt =
            (i + 1u == k - 1u) ? (branches[frame.branch_list_begin + k - 1u] + shift)
                               : (frame.body_start + i + 1u);
        insts[frame.body_start + i] = Inst{Op::Split, 0, b_start, next_alt};
    }
    branches.truncate(frame.branch_list_begin);
    return {};
}

// Parse `{m}`, `{m,}`, `{m,n}`. Returns false if `{` is not a valid quantifier.
auto try_parse_brace(std::string_view expr, std::size_t pos, std::uint32_t max_repeat,
                     std::size_t& next_pos, std::uint32_t& min_out,
                     std::uint32_t& max_out, bool& unbounded_out) noexcept -> Expected<bool> {
    std::size_t i = pos + 1;
    if (i >= expr.size() || expr[i] < '0' || expr[i] > '9') return false;
    std::uint64_t m = 0;
    bool overflow = false;
    while (i < expr.size() && expr[i] >= '0' && expr[i] <= '9') {
        m = m * 10u + static_cast<std::uint64_t>(expr[i] - '0');
        if (m > max_repeat) overflow = true;
        ++i;
    }
    if (i < expr.size() && expr[i] == '}') {
        if (overflow) return std::unexpected(InternalError::SecurityLimit);
        next_pos = i + 1;
        min_out = static_cast<std::uint32_t>(m);
        max_out = static_cast<std::uint32_t>(m);
        unbounded_out = false;
        return true;
    }
    if (i >= expr.size() || expr[i] != ',') return false;
    ++i;
    if (i < expr.size() && expr[i] == '}') {
        if (overflow) return std::unexpected(InternalError::SecurityLimit);
        next_pos = i + 1;
        min_out = static_cast<std::uint32_t>(m);
        max_out = static_cast<std::uint32_t>(m);
        unbounded_out = true;
        return true;
    }
    if (i >= expr.size() || expr[i] < '0' || expr[i] > '9') return false;
    std::uint64_t n = 0;
    while (i < expr.size() && expr[i] >= '0' && expr[i] <= '9') {
        n = n * 10u + static_cast<std::uint64_t>(expr[i] - '0');
        if (n > max_repeat) overflow = true;
        ++i;
    }
    if (i >= expr.size() || expr[i] != '}') return false;
    if (overflow) return std::unexpected(InternalError::SecurityLimit);
    if (n < m) return std::unexpected(InternalError::InvalidArgument);
    next_pos = i + 1;
    min_out = static_cast<std::uint32_t>(m);
    max_out = static_cast<std::uint32_t>(n);
    unbounded_out = false;
    return true;
}

auto apply_quantifier(Buf<Inst>& insts, GroupFrame& frame, std::uint32_t min_rep,
                      std::uint32_t max_rep, bool unbounded, bool lazy,
                      std::uint32_t max_states) noexcept -> Expected<void> {
    if (frame.last_atom_begin == kNoTarget || frame.atom_quantified) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    const std::uint32_t a0 = frame.last_atom_begin;
    const std::uint32_t a1 = frame.last_atom_end;
    const std::uint32_t atom_len = a1 - a0;
    frame.atom_quantified = true;

    auto wrap_optional = [&](std::uint32_t b0, std::uint32_t b1) noexcept -> Expected<void> {
        if (auto r = shift_tail(insts, b0, 1, max_states); !r) return r;
        const std::uint32_t after = b1 + 1;
        insts[b0] = lazy ? Inst{Op::Split, 0, after, b0 + 1}
                         : Inst{Op::Split, 0, b0 + 1, after};
        return {};
    };
    auto wrap_star = [&](std::uint32_t b0, std::uint32_t b1) noexcept -> Expected<void> {
        if (auto r = shift_tail(insts, b0, 1, max_states); !r) return r;
        const std::uint32_t jump_pos = b1 + 1;
        const std::uint32_t after = jump_pos + 1;
        if (after > max_states) return std::unexpected(InternalError::SecurityLimit);
        insts[b0] = lazy ? Inst{Op::Split, 0, after, b0 + 1}
                         : Inst{Op::Split, 0, b0 + 1, after};
        return insts.push(Inst{Op::Jump, 0, b0, kNoTarget});
    };
    auto wrap_plus = [&](std::uint32_t b0, std::uint32_t b1) noexcept -> Expected<void> {
        const std::uint32_t after = b1 + 1;
        if (after > max_states) return std::unexpected(InternalError::SecurityLimit);
        return insts.push(lazy ? Inst{Op::Split, 0, after, b0}
                               : Inst{Op::Split, 0, b0, after});
    };

    if (!unbounded && min_rep == 0 && max_rep == 0) {
        insts.truncate(a0);
        frame.last_atom_end = a0;
        return {};
    }
    if (!unbounded && min_rep == 1 && max_rep == 1) {
        return {};
    }
    if (!unbounded && min_rep == 0 && max_rep == 1) {
        if (auto r = wrap_optional(a0, a1); !r) return r;
        frame.last_atom_end = static_cast<std::uint32_t>(insts.size());
        return {};
    }
    if (unbounded && min_rep == 0) {
        if (auto r = wrap_star(a0, a1); !r) return r;
        frame.last_atom_end = static_cast<std::uint32_t>(insts.size());
        return {};
    }
    if (unbounded && min_rep == 1) {
        if (auto r = wrap_plus(a0, a1); !r) return r;
        frame.last_atom_end = static_cast<std::uint32_t>(insts.size());
        return {};
    }

    // General {m}, {m,}, {m,n} expansion with upfront state-budget check.
    const std::uint32_t copies = unbounded ? min_rep : max_rep;
    const std::uint32_t extra_splits = unbounded ? 1u : (max_rep - min_rep);
    if (atom_len > 0 && (std::uint64_t(copies - 1u) * atom_len + extra_splits + insts.size() > max_states)) {
        return std::unexpected(InternalError::SecurityLimit);
    }

    if (unbounded) {
        std::uint32_t last_begin = a0;
        for (std::uint32_t c = 1; c < min_rep; ++c) {
            auto nb = clone_fragment(insts, a0, a1, max_states);
            if (!nb) return std::unexpected(nb.error());
            last_begin = *nb;
        }
        if (auto r = wrap_plus(last_begin, static_cast<std::uint32_t>(insts.size())); !r) return r;
        frame.last_atom_end = static_cast<std::uint32_t>(insts.size());
        return {};
    }

    // Bounded {m,n}: emit m mandatory copies, then (n - m) optional copies.
    const std::uint32_t mandatory = min_rep;
    const std::uint32_t optional = max_rep - min_rep;
    if (mandatory == 0) {
        // Reuse original atom as the first optional copy after cloning remaining ones.
        for (std::uint32_t c = 1; c < optional; ++c) {
            auto nb = clone_fragment(insts, a0, a1, max_states);
            if (!nb) return std::unexpected(nb.error());
            if (auto r = wrap_optional(*nb, static_cast<std::uint32_t>(insts.size())); !r) return r;
        }
        if (auto r = wrap_optional(a0, a1); !r) return r;
        // Note: wrap_optional(a0, a1) shifted the clones right by 1, updating all their targets.
        frame.last_atom_end = static_cast<std::uint32_t>(insts.size());
        return {};
    }

    for (std::uint32_t c = 1; c < mandatory; ++c) {
        auto nb = clone_fragment(insts, a0, a1, max_states);
        if (!nb) return std::unexpected(nb.error());
    }
    for (std::uint32_t c = 0; c < optional; ++c) {
        auto nb = clone_fragment(insts, a0, a1, max_states);
        if (!nb) return std::unexpected(nb.error());
        if (auto r = wrap_optional(*nb, static_cast<std::uint32_t>(insts.size())); !r) return r;
    }
    frame.last_atom_end = static_cast<std::uint32_t>(insts.size());
    return {};
}

} // namespace

// Fast capture-free Thompson NFA for full_match.
auto Pattern::Program::run_full_match(std::string_view text,
                                      const PatternLimits& limits, LocalAlloc& alloc,
                                      std::uint64_t* steps_out) const noexcept -> Expected<bool> {
    if (limits.cancel.requested()) return std::unexpected(InternalError::Cancelled);
    const auto& prog = *this;
    const std::uint32_t n = prog.inst_count;
    const Inst* insts = prog.insts();

    Buf<std::uint32_t> curr(alloc), next(alloc), stack(alloc), visited(alloc);
    if (auto r = curr.reserve(n); !r) return std::unexpected(r.error());
    if (auto r = next.reserve(n); !r) return std::unexpected(r.error());
    if (auto r = stack.reserve(n); !r) return std::unexpected(r.error());
    if (auto r = visited.resize(n, 0); !r) return std::unexpected(r.error());

    std::uint32_t gen = 1;
    std::uint64_t steps = 0;

    auto add_closure = [&](Buf<std::uint32_t>& list, std::uint32_t start_pc,
                           std::size_t pos) noexcept -> Expected<void> {
        stack.clear();
        if (auto r = stack.push(start_pc); !r) return r;
        while (!stack.empty()) {
            const std::uint32_t pc = stack.back();
            stack.pop_back();
            if (pc >= n || visited[pc] == gen) continue;
            visited[pc] = gen;
            if ((++steps & 255u) == 0u && limits.cancel.requested()) {
                return std::unexpected(InternalError::Cancelled);
            }
            if (steps > limits.max_steps) {
                return std::unexpected(InternalError::SecurityLimit);
            }
            const Inst& in = insts[pc];
            switch (in.op) {
            case Op::Split:
                if (auto r = stack.push(in.out1); !r) return r;
                if (auto r = stack.push(in.out); !r) return r;
                break;
            case Op::Jump:
            case Op::Save:
                if (auto r = stack.push(in.out); !r) return r;
                break;
            case Op::AnchorStart:
                if (pos == 0 || (prog.multiline && pos > 0 && text[pos - 1] == '\n')) {
                    if (auto r = stack.push(in.out); !r) return r;
                }
                break;
            case Op::AnchorEnd:
                if (pos == text.size() || (prog.multiline && pos < text.size() && text[pos] == '\n')) {
                    if (auto r = stack.push(in.out); !r) return r;
                }
                break;
            case Op::WordBound:
                if (is_word_boundary(text, pos)) {
                    if (auto r = stack.push(in.out); !r) return r;
                }
                break;
            case Op::NotWordBound:
                if (!is_word_boundary(text, pos)) {
                    if (auto r = stack.push(in.out); !r) return r;
                }
                break;
            default:
                if (auto r = list.push(pc); !r) return r;
                break;
            }
        }
        return {};
    };

    if (auto r = add_closure(curr, 0, 0); !r) return std::unexpected(r.error());

    std::size_t pos = 0;
    while (pos < text.size() && !curr.empty()) {
        const auto cp = decode_utf8(text, pos);
        const std::size_t next_pos = pos + cp.len;
        next.clear();
        if (++gen == 0) {
            std::memset(visited.data(), 0, n * sizeof(std::uint32_t));
            gen = 1;
        }
        for (std::size_t i = 0; i < curr.size(); ++i) {
            const Inst& in = insts[curr[i]];
            if (prog.match_atom(in, cp.cp)) {
                if (auto r = add_closure(next, in.out, next_pos); !r) {
                    return std::unexpected(r.error());
                }
            }
        }
        curr.swap_with(next);
        pos = next_pos;
    }

    if (steps_out) *steps_out = steps;
    if (pos != text.size()) return false;
    for (std::size_t i = 0; i < curr.size(); ++i) {
        if (insts[curr[i]].op == Op::Match) return true;
    }
    return false;
}

namespace {

struct Thread {
    std::uint32_t pc = 0;
    std::array<std::size_t, kMaxSlots> slots{};
};

struct DeadRange {
    std::size_t begin = PatternSpan::kUnmatched;
    std::size_t end = PatternSpan::kUnmatched;
};

struct PikeWorkspace {
    Buf<Thread> curr;
    Buf<Thread> next;
    Buf<Thread> stack;
    Buf<std::uint32_t> visited;
    Buf<DeadRange> dead;
    Buf<DeadRange> run_dead;
    std::uint32_t gen = 0;

    explicit PikeWorkspace(LocalAlloc& alloc) noexcept
        : curr(alloc), next(alloc), stack(alloc), visited(alloc), dead(alloc), run_dead(alloc) {}

    auto init(std::uint32_t n) noexcept -> Expected<void> {
        if (auto r = curr.reserve(n); !r) return r;
        if (auto r = next.reserve(n); !r) return r;
        if (auto r = stack.reserve(n); !r) return r;
        if (auto r = visited.resize(n, 0); !r) return r;
        if (auto r = dead.resize(n, DeadRange{}); !r) return r;
        if (auto r = run_dead.resize(n, DeadRange{}); !r) return r;
        return {};
    }

    auto next_gen() noexcept -> std::uint32_t {
        if (++gen == 0) {
            std::memset(visited.data(), 0, visited.size() * sizeof(std::uint32_t));
            gen = 1;
        }
        return gen;
    }
};

} // namespace

// Single leftmost-first PikeVM search starting at or after `from`.
// When `use_dead` is true (inside `find_all`), failed lookahead after `best`
// records provably dead `(state, contiguous_pos_range)` intervals so repeated
// matches never re-scan the same failing suffix quadratically.
auto Pattern::Program::run_pike_search(std::string_view text, std::size_t from,
                                       const PatternLimits& limits, PikeWorkspace& ws,
                                       bool use_dead, std::uint64_t& steps_budget_used) const noexcept -> Expected<PatternMatch> {
    if (limits.cancel.requested()) return std::unexpected(InternalError::Cancelled);
    const auto& prog = *this;
    const std::uint32_t n = prog.inst_count;
    const Inst* insts = prog.insts();
    const std::uint64_t steps_start = steps_budget_used;

    ws.curr.clear();
    ws.next.clear();

    bool found = false;
    bool superseded_after_first = false;
    std::size_t lookahead_start = PatternSpan::kUnmatched;
    std::size_t prev_lookahead_pos = PatternSpan::kUnmatched;
    std::array<std::size_t, kMaxSlots> best_slots{};
    best_slots.fill(PatternSpan::kUnmatched);

    if (use_dead) {
        for (std::uint32_t i = 0; i < n; ++i) ws.run_dead[i] = DeadRange{};
    }

    auto is_dead = [&](std::uint32_t pc, std::size_t pos) noexcept -> bool {
        if (!use_dead) return false;
        const auto& d = ws.dead[pc];
        return d.begin != PatternSpan::kUnmatched && pos >= d.begin && pos <= d.end;
    };

    auto record_lookahead = [&](std::uint32_t pc, std::size_t pos) noexcept {
        if (!use_dead || !found || superseded_after_first) return;
        auto& r = ws.run_dead[pc];
        if (r.begin == PatternSpan::kUnmatched) {
            r.begin = pos;
            r.end = pos;
        } else if (prev_lookahead_pos != PatternSpan::kUnmatched && r.end == prev_lookahead_pos) {
            r.end = pos;
        }
    };

    auto add_thread = [&](Buf<Thread>& list, const Thread& seed, std::size_t pos,
                          std::uint32_t g) noexcept -> Expected<void> {
        ws.stack.clear();
        if (auto r = ws.stack.push(seed); !r) return r;
        while (!ws.stack.empty()) {
            Thread t = ws.stack.back();
            ws.stack.pop_back();
            if (t.pc >= n || ws.visited[t.pc] == g || is_dead(t.pc, pos)) continue;
            ws.visited[t.pc] = g;
            if ((++steps_budget_used & 255u) == 0u && limits.cancel.requested()) {
                return std::unexpected(InternalError::Cancelled);
            }
            if (steps_budget_used > limits.max_steps) {
                return std::unexpected(InternalError::SecurityLimit);
            }
            const Inst& in = insts[t.pc];
            switch (in.op) {
            case Op::Split: {
                Thread t1 = t;
                t1.pc = in.out1;
                t.pc = in.out;
                if (auto r = ws.stack.push(t1); !r) return r;
                if (auto r = ws.stack.push(t); !r) return r;
                break;
            }
            case Op::Jump:
                t.pc = in.out;
                if (auto r = ws.stack.push(t); !r) return r;
                break;
            case Op::Save:
                if (in.data < kMaxSlots) t.slots[in.data] = pos;
                t.pc = in.out;
                if (auto r = ws.stack.push(t); !r) return r;
                break;
            case Op::AnchorStart:
                if (pos == 0 || (prog.multiline && pos > 0 && text[pos - 1] == '\n')) {
                    t.pc = in.out;
                    if (auto r = ws.stack.push(t); !r) return r;
                }
                break;
            case Op::AnchorEnd:
                if (pos == text.size() || (prog.multiline && pos < text.size() && text[pos] == '\n')) {
                    t.pc = in.out;
                    if (auto r = ws.stack.push(t); !r) return r;
                }
                break;
            case Op::WordBound:
                if (is_word_boundary(text, pos)) {
                    t.pc = in.out;
                    if (auto r = ws.stack.push(t); !r) return r;
                }
                break;
            case Op::NotWordBound:
                if (!is_word_boundary(text, pos)) {
                    t.pc = in.out;
                    if (auto r = ws.stack.push(t); !r) return r;
                }
                break;
            default:
                if (auto r = list.push(t); !r) return r;
                break;
            }
        }
        return {};
    };

    Thread init_thread{};
    init_thread.pc = 0;
    init_thread.slots.fill(PatternSpan::kUnmatched);

    std::size_t pos = from;
    const std::uint32_t g0 = ws.next_gen();
    if (auto r = add_thread(ws.curr, init_thread, pos, g0); !r) {
        return std::unexpected(r.error());
    }

    for (;;) {
        const bool at_end = pos >= text.size();
        const auto cp = at_end ? Codepoint{0, 0} : decode_utf8(text, pos);
        const std::size_t next_pos = pos + cp.len;

        ws.next.clear();
        const std::uint32_t g_next = ws.next_gen();

        for (std::size_t i = 0; i < ws.curr.size(); ++i) {
            const Thread& t = ws.curr[i];
            const Inst& in = insts[t.pc];
            if (in.op == Op::Match) {
                if (found && pos > lookahead_start) {
                    superseded_after_first = true;
                }
                if (!found) {
                    lookahead_start = pos;
                }
                found = true;
                best_slots = t.slots;
                // Higher-priority match wins over all remaining threads in `curr`.
                break;
            }
            if (found && !superseded_after_first && pos >= lookahead_start) {
                record_lookahead(t.pc, pos);
            }
            if (!at_end && prog.match_atom(in, cp.cp)) {
                Thread adv = t;
                adv.pc = in.out;
                if (auto r = add_thread(ws.next, adv, next_pos, g_next); !r) {
                    return std::unexpected(r.error());
                }
            }
        }

        if (found && !superseded_after_first && pos >= lookahead_start) {
            prev_lookahead_pos = pos;
        }

        if (at_end) break;

        if (!found) {
            // Unanchored leftmost-first: spawn new start thread at lowest priority.
            if (auto r = add_thread(ws.next, init_thread, next_pos, g_next); !r) {
                return std::unexpected(r.error());
            }
        } else if (ws.next.empty()) {
            // Best match found and no higher-priority threads survive.
            break;
        }

        ws.curr.swap_with(ws.next);
        pos = next_pos;
    }

    if (use_dead && found && !superseded_after_first) {
        for (std::uint32_t i = 0; i < n; ++i) {
            const auto& r = ws.run_dead[i];
            if (r.begin != PatternSpan::kUnmatched && r.end > r.begin) {
                auto& d = ws.dead[i];
                if (d.begin == PatternSpan::kUnmatched ||
                    (r.end - r.begin) > (d.end - d.begin)) {
                    d = r;
                }
            }
        }
    }

    PatternMatch out{};
    out.group_count = prog.group_count;
    out.steps = steps_budget_used - steps_start;
    out.matched = found;
    if (found) {
        for (std::uint32_t g = 0; g < prog.group_count && g < PatternMatch::kMaxGroups; ++g) {
            out.groups[g].begin = best_slots[g * 2u];
            out.groups[g].end = best_slots[g * 2u + 1u];
        }
    }
    return out;
}

void Pattern::reset() noexcept {
    if (!prog_) return;
    if (alloc_) {
        alloc_->release(budget_, prog_, bytes_);
    } else {
        std::free(prog_);
    }
    prog_ = nullptr;
    alloc_ = nullptr;
    bytes_ = 0;
}

Pattern::Pattern(Pattern&& other) noexcept
    : prog_(std::exchange(other.prog_, nullptr)),
      alloc_(std::exchange(other.alloc_, nullptr)),
      budget_(other.budget_),
      bytes_(std::exchange(other.bytes_, 0)) {}

auto Pattern::operator=(Pattern&& other) noexcept -> Pattern& {
    if (this != &other) {
        reset();
        prog_ = std::exchange(other.prog_, nullptr);
        alloc_ = std::exchange(other.alloc_, nullptr);
        budget_ = other.budget_;
        bytes_ = std::exchange(other.bytes_, 0);
    }
    return *this;
}

Pattern::~Pattern() { reset(); }

auto Pattern::state_count() const noexcept -> std::uint32_t {
    return prog_ ? prog_->inst_count : 0;
}

auto Pattern::group_count() const noexcept -> std::uint32_t {
    return prog_ ? prog_->group_count : 0;
}

auto Pattern::compile(std::string_view expr, PatternOptions options,
                      const PatternLimits& limits, EnvAllocator* alloc,
                      Budget budget) noexcept -> Expected<Pattern> {
    if (limits.cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (expr.size() > limits.max_pattern_bytes) {
        return std::unexpected(InternalError::SecurityLimit);
    }
    if (limits.max_states < 4u || limits.max_group_depth == 0u) {
        return std::unexpected(InternalError::InvalidArgument);
    }

    LocalAlloc la{alloc, budget, 0, limits.max_memory_bytes};
    Buf<Inst> insts(la);
    Buf<CharClass> classes(la);
    Buf<Range> ranges(la);
    Buf<GroupFrame> frames(la);
    Buf<std::uint32_t> branches(la);

    const std::uint32_t max_captures = std::min(limits.max_captures, PatternMatch::kMaxGroups);
    std::uint32_t next_capture = 1;

    // Outer implicit group 0: Save(0) <body...> Save(1) Match
    if (auto r = insts.push(Inst{Op::Save, 0, 1, kNoTarget}); !r) {
        return std::unexpected(r.error());
    }
    GroupFrame root{};
    root.group_start = 0;
    root.body_start = 1;
    root.capture_idx = 0;
    root.branch_list_begin = 0;
    root.branch_count = 1;
    if (auto r = branches.push(1); !r) return std::unexpected(r.error());
    if (auto r = frames.push(root); !r) return std::unexpected(r.error());

    auto emit_inst = [&](const Inst& in) noexcept -> Expected<std::uint32_t> {
        if (insts.size() >= limits.max_states) {
            return std::unexpected(InternalError::SecurityLimit);
        }
        const auto pc = static_cast<std::uint32_t>(insts.size());
        Inst copy = in;
        if (copy.out == kNoTarget && copy.op != Op::Match) copy.out = pc + 1u;
        if (auto r = insts.push(copy); !r) return std::unexpected(r.error());
        return pc;
    };

    std::size_t pos = 0;
    while (pos < expr.size()) {
        if ((pos & 255u) == 0u && limits.cancel.requested()) {
            return std::unexpected(InternalError::Cancelled);
        }
        auto& cur = frames.back();
        const char ch = expr[pos];

        if (ch == '(') {
            if (frames.size() >= limits.max_group_depth) {
                return std::unexpected(InternalError::SecurityLimit);
            }
            ++pos;
            bool capturing = true;
            if (pos < expr.size() && expr[pos] == '?') {
                if (pos + 1 < expr.size() && expr[pos + 1] == ':') {
                    capturing = false;
                    pos += 2;
                } else {
                    // Lookarounds and unsupported (?...) constructs are rejected explicitly.
                    return std::unexpected(InternalError::InvalidArgument);
                }
            }
            GroupFrame gf{};
            gf.group_start = static_cast<std::uint32_t>(insts.size());
            if (capturing && next_capture < max_captures) {
                gf.capture_idx = next_capture++;
                if (auto r = emit_inst(Inst{Op::Save, gf.capture_idx * 2u, kNoTarget, kNoTarget}); !r) {
                    return std::unexpected(r.error());
                }
            }
            gf.body_start = static_cast<std::uint32_t>(insts.size());
            gf.branch_list_begin = static_cast<std::uint32_t>(branches.size());
            gf.branch_count = 1;
            if (auto r = branches.push(gf.body_start); !r) return std::unexpected(r.error());
            if (auto r = frames.push(gf); !r) return std::unexpected(r.error());
            continue;
        }

        if (ch == ')') {
            if (frames.size() <= 1) return std::unexpected(InternalError::InvalidArgument);
            ++pos;
            GroupFrame finished = frames.back();
            frames.pop_back();
            if (auto r = close_alternation(insts, branches, finished, limits.max_states); !r) {
                return std::unexpected(r.error());
            }
            if (finished.capture_idx != kNoTarget) {
                if (auto r = emit_inst(Inst{Op::Save, finished.capture_idx * 2u + 1u, kNoTarget, kNoTarget}); !r) {
                    return std::unexpected(r.error());
                }
            }
            auto& parent = frames.back();
            parent.last_atom_begin = finished.group_start;
            parent.last_atom_end = static_cast<std::uint32_t>(insts.size());
            parent.atom_quantified = false;
            continue;
        }

        if (ch == '|') {
            ++pos;
            if (auto r = emit_inst(Inst{Op::Jump, 0, kPatchAltEnd, kNoTarget}); !r) {
                return std::unexpected(r.error());
            }
            if (auto r = branches.push(static_cast<std::uint32_t>(insts.size())); !r) {
                return std::unexpected(r.error());
            }
            cur.branch_count += 1;
            cur.last_atom_begin = kNoTarget;
            cur.last_atom_end = kNoTarget;
            cur.atom_quantified = false;
            continue;
        }

        if (ch == '*' || ch == '+' || ch == '?') {
            ++pos;
            bool lazy = false;
            if (pos < expr.size() && expr[pos] == '?') {
                lazy = true;
                ++pos;
            }
            const std::uint32_t min_rep = (ch == '+') ? 1u : 0u;
            const std::uint32_t max_rep = (ch == '?') ? 1u : 0u;
            const bool unbounded = (ch != '?');
            if (auto r = apply_quantifier(insts, cur, min_rep, max_rep, unbounded, lazy, limits.max_states); !r) {
                return std::unexpected(r.error());
            }
            continue;
        }

        if (ch == '{') {
            std::size_t next_pos = pos;
            std::uint32_t min_rep = 0, max_rep = 0;
            bool unbounded = false;
            auto parsed = try_parse_brace(expr, pos, limits.max_repeat, next_pos, min_rep, max_rep, unbounded);
            if (!parsed) return std::unexpected(parsed.error());
            if (*parsed) {
                pos = next_pos;
                bool lazy = false;
                if (pos < expr.size() && expr[pos] == '?') {
                    lazy = true;
                    ++pos;
                }
                if (auto r = apply_quantifier(insts, cur, min_rep, max_rep, unbounded, lazy, limits.max_states); !r) {
                    return std::unexpected(r.error());
                }
                continue;
            }
            // Fall through: literal '{'
        }

        if (ch == '.') {
            ++pos;
            auto pc = emit_inst(Inst{Op::Any, 0, kNoTarget, kNoTarget});
            if (!pc) return std::unexpected(pc.error());
            cur.last_atom_begin = *pc;
            cur.last_atom_end = *pc + 1u;
            cur.atom_quantified = false;
            continue;
        }

        if (ch == '^' || ch == '$') {
            ++pos;
            auto pc = emit_inst(Inst{ch == '^' ? Op::AnchorStart : Op::AnchorEnd, 0, kNoTarget, kNoTarget});
            if (!pc) return std::unexpected(pc.error());
            cur.last_atom_begin = kNoTarget;
            cur.last_atom_end = kNoTarget;
            cur.atom_quantified = false;
            continue;
        }

        if (ch == '[') {
            ++pos;
            bool negated = false;
            if (pos < expr.size() && expr[pos] == '^') {
                negated = true;
                ++pos;
            }
            const auto range_begin = static_cast<std::uint32_t>(ranges.size());
            bool closed = false;
            bool first = true;
            while (pos < expr.size()) {
                if (expr[pos] == ']' && !first) {
                    ++pos;
                    closed = true;
                    break;
                }
                first = false;
                char32_t lo = 0;
                char shorthand = 0;
                if (expr[pos] == '\\') {
                    ++pos;
                    if (auto r = parse_escape_char(expr, pos, true, lo, shorthand); !r) {
                        return std::unexpected(r.error());
                    }
                } else {
                    const auto d = decode_utf8(expr, pos);
                    pos += d.len;
                    lo = d.cp;
                }
                if (shorthand) {
                    if (auto r = append_shorthand_ranges(ranges, shorthand); !r) {
                        return std::unexpected(r.error());
                    }
                    continue;
                }
                if (pos + 1 < expr.size() && expr[pos] == '-' && expr[pos + 1] != ']') {
                    ++pos;
                    char32_t hi = 0;
                    char hi_short = 0;
                    if (expr[pos] == '\\') {
                        ++pos;
                        if (auto r = parse_escape_char(expr, pos, true, hi, hi_short); !r) {
                            return std::unexpected(r.error());
                        }
                    } else {
                        const auto d = decode_utf8(expr, pos);
                        pos += d.len;
                        hi = d.cp;
                    }
                    if (hi_short || hi < lo) {
                        return std::unexpected(InternalError::InvalidArgument);
                    }
                    if (auto r = ranges.push(Range{lo, hi}); !r) return std::unexpected(r.error());
                } else {
                    if (auto r = ranges.push(Range{lo, lo}); !r) return std::unexpected(r.error());
                }
            }
            if (!closed) return std::unexpected(InternalError::InvalidArgument);
            const auto cls_idx = static_cast<std::uint32_t>(classes.size());
            if (auto r = classes.push(CharClass{range_begin,
                                                static_cast<std::uint32_t>(ranges.size()) - range_begin,
                                                negated});
                !r) {
                return std::unexpected(r.error());
            }
            auto pc = emit_inst(Inst{Op::Class, cls_idx, kNoTarget, kNoTarget});
            if (!pc) return std::unexpected(pc.error());
            cur.last_atom_begin = *pc;
            cur.last_atom_end = *pc + 1u;
            cur.atom_quantified = false;
            continue;
        }

        if (ch == '\\') {
            ++pos;
            char32_t cp = 0;
            char shorthand = 0;
            if (auto r = parse_escape_char(expr, pos, false, cp, shorthand); !r) {
                return std::unexpected(r.error());
            }
            if (shorthand == 'b' || shorthand == 'B') {
                auto pc = emit_inst(Inst{shorthand == 'b' ? Op::WordBound : Op::NotWordBound,
                                         0, kNoTarget, kNoTarget});
                if (!pc) return std::unexpected(pc.error());
                cur.last_atom_begin = kNoTarget;
                cur.last_atom_end = kNoTarget;
                cur.atom_quantified = false;
            } else if (shorthand) {
                const auto range_begin = static_cast<std::uint32_t>(ranges.size());
                if (auto r = append_shorthand_ranges(ranges, shorthand); !r) {
                    return std::unexpected(r.error());
                }
                const auto cls_idx = static_cast<std::uint32_t>(classes.size());
                if (auto r = classes.push(CharClass{range_begin,
                                                    static_cast<std::uint32_t>(ranges.size()) - range_begin,
                                                    false});
                    !r) {
                    return std::unexpected(r.error());
                }
                auto pc = emit_inst(Inst{Op::Class, cls_idx, kNoTarget, kNoTarget});
                if (!pc) return std::unexpected(pc.error());
                cur.last_atom_begin = *pc;
                cur.last_atom_end = *pc + 1u;
                cur.atom_quantified = false;
            } else {
                const char32_t target = options.ignore_case ? fold_ascii(cp) : cp;
                auto pc = emit_inst(Inst{Op::Char, static_cast<std::uint32_t>(target), kNoTarget, kNoTarget});
                if (!pc) return std::unexpected(pc.error());
                cur.last_atom_begin = *pc;
                cur.last_atom_end = *pc + 1u;
                cur.atom_quantified = false;
            }
            continue;
        }

        // Ordinary literal codepoint (including multi-byte UTF-8).
        const auto d = decode_utf8(expr, pos);
        pos += d.len;
        const char32_t target = options.ignore_case ? fold_ascii(d.cp) : d.cp;
        auto pc = emit_inst(Inst{Op::Char, static_cast<std::uint32_t>(target), kNoTarget, kNoTarget});
        if (!pc) return std::unexpected(pc.error());
        cur.last_atom_begin = *pc;
        cur.last_atom_end = *pc + 1u;
        cur.atom_quantified = false;
    }

    if (frames.size() != 1) return std::unexpected(InternalError::InvalidArgument);
    if (auto r = close_alternation(insts, branches, frames.back(), limits.max_states); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = emit_inst(Inst{Op::Save, 1, kNoTarget, kNoTarget}); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = emit_inst(Inst{Op::Match, 0, kNoTarget, kNoTarget}); !r) {
        return std::unexpected(r.error());
    }

    const auto ic = static_cast<std::uint32_t>(insts.size());
    const auto cc = static_cast<std::uint32_t>(classes.size());
    const auto rc = static_cast<std::uint32_t>(ranges.size());
    const std::size_t total_bytes = Program::alloc_bytes(ic, cc, rc);

    void* mem = nullptr;
    if (alloc) {
        auto res = alloc->allocate(budget, total_bytes);
        if (!res) return std::unexpected(res.error());
        mem = *res;
    } else {
        if (total_bytes > limits.max_memory_bytes) {
            return std::unexpected(InternalError::BudgetExceeded);
        }
        mem = std::malloc(total_bytes);
        if (!mem) return std::unexpected(InternalError::BudgetExceeded);
    }

    auto* prog = new (mem) Program{};
    prog->inst_count = ic;
    prog->class_count = cc;
    prog->range_count = rc;
    prog->group_count = next_capture;
    prog->ignore_case = options.ignore_case;
    prog->dot_all = options.dot_all;
    prog->multiline = options.multiline;
    if (ic) std::memcpy(prog->insts_mut(), insts.data(), std::size_t(ic) * sizeof(Inst));
    if (cc) std::memcpy(prog->classes_mut(), classes.data(), std::size_t(cc) * sizeof(CharClass));
    if (rc) std::memcpy(prog->ranges_mut(), ranges.data(), std::size_t(rc) * sizeof(Range));

    Pattern pat;
    pat.prog_ = prog;
    pat.alloc_ = alloc;
    pat.budget_ = budget;
    pat.bytes_ = total_bytes;
    return pat;
}

auto Pattern::full_match(std::string_view text, const PatternLimits& limits,
                         EnvAllocator* alloc, Budget budget,
                         std::uint64_t* steps_out) const noexcept -> Expected<bool> {
    if (!prog_) return std::unexpected(InternalError::InvalidArgument);
    LocalAlloc la{alloc, budget, 0, limits.max_memory_bytes};
    return prog_->run_full_match(text, limits, la, steps_out);
}

auto Pattern::search(std::string_view text, std::size_t from, const PatternLimits& limits,
                     EnvAllocator* alloc, Budget budget) const noexcept -> Expected<PatternMatch> {
    if (!prog_ || from > text.size()) return std::unexpected(InternalError::InvalidArgument);
    LocalAlloc la{alloc, budget, 0, limits.max_memory_bytes};
    PikeWorkspace ws(la);
    if (auto r = ws.init(prog_->inst_count); !r) return std::unexpected(r.error());
    std::uint64_t steps = 0;
    return prog_->run_pike_search(text, from, limits, ws, false, steps);
}

auto Pattern::find_all(std::string_view text, void* ctx, MatchCallback cb,
                       const PatternLimits& limits, EnvAllocator* alloc, Budget budget,
                       std::uint64_t* total_steps_out) const noexcept -> Expected<std::size_t> {
    if (!prog_) return std::unexpected(InternalError::InvalidArgument);
    LocalAlloc la{alloc, budget, 0, limits.max_memory_bytes};
    PikeWorkspace ws(la);
    if (auto r = ws.init(prog_->inst_count); !r) return std::unexpected(r.error());

    std::uint64_t total_steps = 0;
    std::size_t count = 0;
    std::size_t pos = 0;
    while (pos <= text.size()) {
        auto m = prog_->run_pike_search(text, pos, limits, ws, true, total_steps);
        if (!m) {
            if (total_steps_out) *total_steps_out = total_steps;
            return std::unexpected(m.error());
        }
        if (!m->matched) break;
        ++count;
        if (cb && !cb(ctx, *m)) break;
        if (m->end() > m->begin()) {
            pos = m->end();
        } else {
            if (m->end() >= text.size()) break;
            pos = m->end() + decode_utf8(text, m->end()).len;
        }
    }
    if (total_steps_out) *total_steps_out = total_steps;
    return count;
}

} // namespace ox
