/**
 * @file CommandSupport.hpp
 * @brief Shared ABI slice readers, value-tree builders, and query diagnostics for domain command handlers.
 */
#pragma once

#include "Transaction.hpp"
#include <charconv>
#include <cmath>
#include <cstring>

namespace ox::abi {
using ox::Budget;
using ox::Text;

inline auto text(openxml_str_t s) noexcept -> Text {
    return s.byte_len ? Text(s.ptr, s.byte_len) : Text{};
}

template<class T>
inline auto item(openxml_slice_t s, unsigned i) noexcept -> const T& {
    return *reinterpret_cast<const T*>(static_cast<const std::byte*>(s.ptr) + std::size_t(i) * s.elem_stride);
}

inline bool build_subtree_ends(const openxml_value_tree_t& tree, ox::Vec<uint32_t>& ends) noexcept {
    if (!ends.reserve(tree.nodes.len)) return false;
    for (uint32_t i = 0; i < tree.nodes.len; ++i) {
        if (!ends.push(i + 1u)) return false;
    }
    for (uint32_t i = tree.nodes.len; i-- > 1u;) {
        const uint32_t p = item<openxml_value_node_t>(tree.nodes, i).parent_idx;
        if (p < i && ends[i] > ends[p]) ends[p] = ends[i];
    }
    return true;
}

inline Text vt_key(const openxml_value_tree_t& tree, const openxml_value_node_t& n) noexcept {
    return n.key_len ? text(tree.utf8_pool).substr(n.key_offset, n.key_len) : Text{};
}

inline Text vt_text(const openxml_value_tree_t& tree, const openxml_value_node_t& n) noexcept {
    return n.text_len ? text(tree.utf8_pool).substr(n.text_offset, n.text_len) : Text{};
}

inline auto keep_arena_text(ox::SlabArena& arena, Text s, Text& out) noexcept -> int {
    if (s.empty()) { out = {}; return OPENXML_OK; }
    auto mem = arena.take(s.size(), 1);
    if (!mem) return status(mem.error());
    std::memcpy(*mem, s.data(), s.size());
    out = Text(reinterpret_cast<const char*>(*mem), s.size());
    return OPENXML_OK;
}

inline auto vt_scalar_to_text(const openxml_value_tree_t& tree, const openxml_value_node_t& n,
                       ox::SlabArena& arena, Text& out) noexcept -> int {
    switch (n.kind) {
    case OPENXML_VALUE_KIND_TEXT:
        out = vt_text(tree, n);
        return OPENXML_OK;
    case OPENXML_VALUE_KIND_NIL:
        out = {};
        return OPENXML_OK;
    case OPENXML_VALUE_KIND_BOOL:
        out = n.integer_value ? Text("true") : Text("false");
        return OPENXML_OK;
    case OPENXML_VALUE_KIND_INTEGER: {
        char buf[32];
        auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), n.integer_value);
        if (ec != std::errc{}) return OPENXML_ERR_INVALID_ARGUMENT;
        return keep_arena_text(arena, Text(buf, static_cast<std::size_t>(ptr - buf)), out);
    }
    case OPENXML_VALUE_KIND_NUMBER: {
        if (!std::isfinite(n.number_value)) return OPENXML_ERR_INVALID_ARGUMENT;
        char buf[64];
        auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), n.number_value);
        if (ec != std::errc{}) return OPENXML_ERR_INVALID_ARGUMENT;
        return keep_arena_text(arena, Text(buf, static_cast<std::size_t>(ptr - buf)), out);
    }
    default:
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
}

// The generated dispatcher passes one per-call diagnostic to every query.
// Result construction and publication share the existing ABI publication phase.
struct QueryDiagnostic {
    unsigned phase{OPENXML_ERROR_PHASE_EXECUTION};
};

// The public ABI uses 32-bit slice lengths and reserves UINT32_MAX for the root's parent.
constexpr bool fits_pool(std::size_t used, std::size_t extra) noexcept {
    return used <= UINT32_MAX && extra <= UINT32_MAX - used;
}
constexpr std::size_t value_nodes_offset =
    (sizeof(openxml_result_view_t) + alignof(openxml_value_node_t) - 1) & ~(alignof(openxml_value_node_t) - 1);
constexpr bool fits_value_layout(std::size_t count, std::size_t bytes) noexcept {
    return count <= UINT32_MAX && bytes <= UINT32_MAX && bytes <= SIZE_MAX - value_nodes_offset &&
           count <= (SIZE_MAX - value_nodes_offset - bytes) / sizeof(openxml_value_node_t);
}
static_assert(fits_pool(UINT32_MAX - 1, 1) && !fits_pool(UINT32_MAX, 1));
static_assert(fits_pool(UINT32_MAX, 0) && !fits_pool(1, UINT32_MAX));
#if SIZE_MAX > UINT32_MAX
static_assert(fits_value_layout(UINT32_MAX, UINT32_MAX));
static_assert(!fits_value_layout(UINT64_C(1) << 32, 0) && !fits_value_layout(0, UINT64_C(1) << 32));
#endif
static_assert(!fits_value_layout(SIZE_MAX, 1) && !fits_value_layout(1, SIZE_MAX));

struct ValueStorage {
    openxml_value_node_t* nodes{};
    char* pool{};
    int allocate(openxml_result_t& result, uint64_t revision, std::size_t count, std::size_t bytes) noexcept {
        if (!fits_value_layout(count, bytes)) return OPENXML_ERR_SECURITY_LIMIT;
#ifdef OPENXML_HANDLE_PROBES
        if (bytes > ox::abi::probe::result_pool_limit) return OPENXML_ERR_SECURITY_LIMIT;
#endif
        const auto total = value_nodes_offset + count * sizeof(openxml_value_node_t) + bytes;
        if (auto r = result.arena.reserve(total); !r) return status(r.error());
        auto block = result.arena.take(total, alignof(openxml_result_view_t));
        if (!block) return status(block.error());
        auto* base = static_cast<std::byte*>(*block);
        auto& v = *(result.value = std::construct_at(reinterpret_cast<openxml_result_view_t*>(base)));
        v.hdr.struct_size = sizeof(v);
        v.hdr.abi_minor = OPENXML_ABI_MINOR;
        v.revision = revision;
        nodes = reinterpret_cast<openxml_value_node_t*>(base + value_nodes_offset);
        pool = reinterpret_cast<char*>(base + value_nodes_offset + count * sizeof(*nodes));
        v.nodes.ptr = nodes;
        v.nodes.len = static_cast<uint32_t>(count);
        v.nodes.elem_stride = sizeof(*nodes);
        v.utf8_pool.ptr = bytes ? pool : nullptr;
        v.utf8_pool.byte_len = static_cast<uint32_t>(bytes);
        return OPENXML_OK;
    }
};

struct ValueTreeBuilder {
    ox::Vec<openxml_value_node_t> nodes;
    ox::String pool;
    bool ok{true};
    int error{OPENXML_ERR_BUDGET_EXCEEDED};
    ValueTreeBuilder(ox::Environment& env, unsigned* phase) noexcept
        : nodes(env.memory, Budget::staging), pool(env.memory, Budget::staging) {
        if (phase) *phase = OPENXML_ERROR_PHASE_PUBLICATION;
    }
    uint32_t add_node(uint32_t parent, uint32_t kind, Text key) noexcept {
        if (!ok) return UINT32_MAX;
        if (nodes.size() >= UINT32_MAX || !fits_pool(pool.size(), key.size())) {
            error = OPENXML_ERR_SECURITY_LIMIT;
            ok = false;
            return UINT32_MAX;
        }
        const uint32_t idx = static_cast<uint32_t>(nodes.size());
        openxml_value_node_t n{};
        n.kind = kind;
        n.parent_idx = parent;
        n.key_offset = static_cast<uint32_t>(pool.size());
        n.key_len = static_cast<uint32_t>(key.size());
        if (!key.empty() && !pool.append(key.data(), key.size())) { ok = false; return UINT32_MAX; }
        if (!nodes.push(n)) { ok = false; return UINT32_MAX; }
        return idx;
    }
    void add_text(uint32_t parent, Text key, Text value) noexcept {
        const uint32_t idx = add_node(parent, OPENXML_VALUE_KIND_TEXT, key);
        if (!ok) return;
        if (!fits_pool(pool.size(), value.size())) {
            error = OPENXML_ERR_SECURITY_LIMIT;
            ok = false;
            return;
        }
        nodes[idx].text_offset = static_cast<uint32_t>(pool.size());
        nodes[idx].text_len = static_cast<uint32_t>(value.size());
        if (!value.empty() && !pool.append(value.data(), value.size())) ok = false;
    }
    void add_int(uint32_t parent, Text key, int64_t value) noexcept {
        const uint32_t idx = add_node(parent, OPENXML_VALUE_KIND_INTEGER, key);
        if (!ok) return;
        nodes[idx].integer_value = value;
    }
    void add_bool(uint32_t parent, Text key, bool value) noexcept {
        const uint32_t idx = add_node(parent, OPENXML_VALUE_KIND_BOOL, key);
        if (!ok) return;
        nodes[idx].integer_value = value ? 1 : 0;
    }
    void add_double(uint32_t parent, Text key, double value) noexcept {
        const uint32_t idx = add_node(parent, OPENXML_VALUE_KIND_NUMBER, key);
        if (!ok) return;
        nodes[idx].number_value = value;
    }
    int materialize(openxml_result_t& result, uint64_t revision) const noexcept {
        if (!ok) return error;
        ValueStorage dst;
        if (int e = dst.allocate(result, revision, nodes.size(), pool.size())) return e;
        if (nodes.size()) std::memcpy(dst.nodes, nodes.data(), nodes.size() * sizeof(*dst.nodes));
        if (pool.size()) std::memcpy(dst.pool, pool.data(), pool.size());
        return OPENXML_OK;
    }
};

} // namespace ox::abi
