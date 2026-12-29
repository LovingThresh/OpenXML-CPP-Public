#include "CommandSupport.hpp"
#include "WordCommands.hpp"
#include "SheetCommands.hpp"
#include "DeckCommands.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstring>
#include <optional>
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define OX_HAS_SSE2 1
#endif

using namespace ox::abi;
using namespace ox::abi::cmd;
namespace {
auto check(openxml_str_t s, ox::Cancel cancel = {}) noexcept -> int {
    if (!ptr_pad_zero(s) || s.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((!s.ptr && s.byte_len) || s.byte_len > (64u << 20) ||
        UINTPTR_MAX-reinterpret_cast<uintptr_t>(s.ptr) < s.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    const auto* bytes = reinterpret_cast<const unsigned char*>(s.ptr);
    unsigned i = 0;
    while (i < s.byte_len) {
        if (cancel.requested()) return OPENXML_ERR_CANCELLED;
        const unsigned chunk_end = std::min<unsigned>(s.byte_len, i + 4096u);
        while (i < chunk_end) {
#if defined(OX_HAS_SSE2)
            // Signed int8_t > 0x1F holds iff 0x20 <= b <= 0x7F (printable ASCII: valid UTF-8 and XML 1.0).
            // Skip SSE2 entry when fewer than 16 bytes remain or on a non-ASCII byte to avoid overhead.
            if (chunk_end - i >= 16u && bytes[i] >= 0x20u && bytes[i] < 0x80u) {
                const __m128i low_bound = _mm_set1_epi8(0x1F);
                while (i + 32 <= chunk_end) {
                    const __m128i v0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(bytes + i));
                    const __m128i v1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(bytes + i + 16));
                    const __m128i ok = _mm_and_si128(_mm_cmpgt_epi8(v0, low_bound), _mm_cmpgt_epi8(v1, low_bound));
                    if (_mm_movemask_epi8(ok) == 0xFFFF) {
                        i += 32;
                        continue;
                    }
                    break;
                }
                if (i + 16 <= chunk_end) {
                    const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(bytes + i));
                    if (_mm_movemask_epi8(_mm_cmpgt_epi8(v, low_bound)) == 0xFFFF) {
                        i += 16;
                        continue;
                    }
                }
                if (i >= chunk_end) break;
            }
#endif
            unsigned c = bytes[i++];
            if (c < 128) {
                if (c < 32 && c != 9 && c != 10 && c != 13) return OPENXML_ERR_INVALID_UTF8_OR_XML;
                continue;
            }
            // Tight fast path for 3-byte BMP UTF-8 sequences (CJK/Hangul/Kana, excluding E0/ED/EF).
            if ((c >= 0xe1u && c <= 0xecu) || c == 0xeeu) {
                if (s.byte_len - i < 2u) return OPENXML_ERR_INVALID_UTF8_OR_XML;
                const unsigned b1 = bytes[i];
                const unsigned b2 = bytes[i + 1];
                if ((b1 & 0xc0u) != 0x80u || (b2 & 0xc0u) != 0x80u) return OPENXML_ERR_INVALID_UTF8_OR_XML;
                i += 2u;
                continue;
            }
            if (c < 0xc2 || c > 0xf4) return OPENXML_ERR_INVALID_UTF8_OR_XML;
            unsigned extra = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
            if (extra > s.byte_len - i) return OPENXML_ERR_INVALID_UTF8_OR_XML;
            unsigned cp = c & (0x3f >> extra);
            for (unsigned j = 0; j < extra; ++j) {
                unsigned b = bytes[i++];
                if ((b & 0xc0) != 0x80) return OPENXML_ERR_INVALID_UTF8_OR_XML;
                cp = (cp << 6) | (b & 0x3f);
            }
            if ((extra == 2 && cp < 0x800) || (extra == 3 && cp < 0x10000) ||
                (cp >= 0xd800 && cp <= 0xdfff) || cp > 0x10ffff || cp == 0xfffe || cp == 0xffff)
                return OPENXML_ERR_INVALID_UTF8_OR_XML;
        }
    }
    return OPENXML_OK;
}
// The byte pool has already passed UTF-8 validation. Checking just the
// boundaries keeps overlapping substrings linear in the size of the input.
bool valid_span(openxml_str_t pool, uint32_t offset, uint32_t length) noexcept {
    auto boundary = [&](uint32_t at) {
        return at == pool.byte_len || (static_cast<unsigned char>(pool.ptr[at]) & 0xc0) != 0x80;
    };
    return offset <= pool.byte_len && length <= pool.byte_len - offset &&
           boundary(offset) && boundary(offset + length);
}

int check_pool(const openxml_value_tree_t& tree, ox::Cancel cancel) noexcept {
    // Only an ancestor on the current preorder path may receive another child.
    std::array<uint32_t, 256> path{};
    size_t depth = 0;
    for (uint32_t i = 0; i < tree.nodes.len; ++i) {
        if (cancel.requested()) return OPENXML_ERR_CANCELLED;
        const auto& node = item<openxml_value_node_t>(tree.nodes, i);
        if (!valid_span(tree.utf8_pool, node.key_offset, node.key_len) ||
            !valid_span(tree.utf8_pool, node.text_offset, node.text_len) ||
            (node.kind != OPENXML_VALUE_KIND_TEXT && node.text_len) ||
            (node.kind == OPENXML_VALUE_KIND_BOOL && node.integer_value != 0 && node.integer_value != 1))
            return OPENXML_ERR_INVALID_ARGUMENT;
        if (!i) {
            if (node.parent_idx != UINT32_MAX || node.key_len) return OPENXML_ERR_INVALID_ARGUMENT;
        } else {
            while (depth && path[depth - 1] != node.parent_idx) --depth;
            if (!depth) return OPENXML_ERR_INVALID_ARGUMENT;
            auto parent = item<openxml_value_node_t>(tree.nodes, node.parent_idx).kind;
            if ((parent == OPENXML_VALUE_KIND_OBJECT) != (node.key_len != 0)) return OPENXML_ERR_INVALID_ARGUMENT;
        }
        if (node.kind == OPENXML_VALUE_KIND_OBJECT || node.kind == OPENXML_VALUE_KIND_ARRAY) {
            if (depth == path.size()) return OPENXML_ERR_SECURITY_LIMIT;
            path[depth++] = i;
        }
    }
    return OPENXML_OK;
}

int check_pool(const openxml_omml_tree_t& tree, ox::Cancel cancel) noexcept {
    constexpr auto none = UINT32_MAX;
    constexpr uint32_t max_nodes = 65536u;
    if (tree.nodes.len == 0 || tree.nodes.len > max_nodes) return OPENXML_ERR_INVALID_ARGUMENT;
    const auto limit = tree.present_bits[0] & 2 ? tree.max_depth_limit : 64;
    if (!limit || limit > 256) return OPENXML_ERR_INVALID_ARGUMENT;
    // Reject invalid UTF-8 or NUL bytes in the pool during O(N) preflight.
    const auto pool = text(tree.utf8_pool);
    for (std::size_t k = 0; k < pool.size(); ) {
        const auto c0 = static_cast<uint8_t>(pool[k]);
        if (c0 == 0) return OPENXML_ERR_INVALID_ARGUMENT;
        if (c0 < 0x80) { ++k; continue; }
        if ((c0 & 0xE0) == 0xC0 && k + 1 < pool.size()) {
            const auto c1 = static_cast<uint8_t>(pool[k + 1]);
            const uint32_t cp = (uint32_t(c0 & 0x1F) << 6) | uint32_t(c1 & 0x3F);
            if ((c1 & 0xC0) != 0x80 || cp < 0x80) return OPENXML_ERR_INVALID_ARGUMENT;
            k += 2;
        } else if ((c0 & 0xF0) == 0xE0 && k + 2 < pool.size()) {
            const auto c1 = static_cast<uint8_t>(pool[k + 1]);
            const auto c2 = static_cast<uint8_t>(pool[k + 2]);
            const uint32_t cp = (uint32_t(c0 & 0x0F) << 12) | (uint32_t(c1 & 0x3F) << 6) | uint32_t(c2 & 0x3F);
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF))
                return OPENXML_ERR_INVALID_ARGUMENT;
            k += 3;
        } else if ((c0 & 0xF8) == 0xF0 && k + 3 < pool.size()) {
            const auto c1 = static_cast<uint8_t>(pool[k + 1]);
            const auto c2 = static_cast<uint8_t>(pool[k + 2]);
            const auto c3 = static_cast<uint8_t>(pool[k + 3]);
            const uint32_t cp = (uint32_t(c0 & 0x07) << 18) | (uint32_t(c1 & 0x3F) << 12) |
                                (uint32_t(c2 & 0x3F) << 6) | uint32_t(c3 & 0x3F);
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80 || cp < 0x10000 || cp > 0x10FFFF)
                return OPENXML_ERR_INVALID_ARGUMENT;
            k += 4;
        } else {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
    }
    uint32_t path[256], depth = 0, expected = 0;
    for (uint32_t i = 0; i < tree.nodes.len; ++i) {
        if (cancel.requested()) return OPENXML_ERR_CANCELLED;
        const auto& node = item<openxml_omml_node_t>(tree.nodes, i);
        if (i != expected || depth >= limit || (i == 0) != (node.kind == OPENXML_OMML_NODE_KIND_ROOT) ||
            (!i && (node.role || node.parent_idx != none || node.next_sibling_idx != none)) ||
            (i && (!depth || node.parent_idx != path[depth - 1])) ||
            (node.first_child_idx != none && node.first_child_idx <= i) ||
            (node.next_sibling_idx != none && node.next_sibling_idx <= i) ||
            !valid_span(tree.utf8_pool, node.text_offset, node.text_len) ||
            (node.kind == OPENXML_OMML_NODE_KIND_RUN) != (node.first_child_idx == none) ||
            (node.kind != OPENXML_OMML_NODE_KIND_RUN && node.text_len) ||
            (node.props_idx != none && (!(tree.present_bits[0] & 1) || node.props_idx >= tree.props_pool.len)))
            return OPENXML_ERR_INVALID_ARGUMENT;
        path[depth++] = i;
        expected = node.first_child_idx;
        while (depth && expected == none)
            expected = item<openxml_omml_node_t>(tree.nodes, path[--depth]).next_sibling_idx;
    }
    return depth || expected != none ? OPENXML_ERR_INVALID_ARGUMENT : OPENXML_OK;
}

template<class T> auto check_slice(openxml_slice_t, ox::Cancel) noexcept -> int;
template<> auto check_slice<openxml_cell_value_t>(openxml_slice_t, ox::Cancel) noexcept -> int;
#include "generated/validate.inc"

template<class T> auto check_slice(openxml_slice_t s, ox::Cancel cancel) noexcept -> int {
    if (!ptr_pad_zero(s)) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!s.len) return OPENXML_OK;
    auto total = std::uint64_t(s.len) * s.elem_stride;
    if constexpr (requires(const T& v) { v.hdr; }) {
        if (!aligned(static_cast<const T*>(s.ptr)) || s.elem_stride < AbiMeta<T>::min_size ||
            s.elem_stride % alignof(T) || total > (256u << 20) ||
            total > UINTPTR_MAX - reinterpret_cast<uintptr_t>(s.ptr))
            return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        for (unsigned i = 0; i < s.len; ++i) {
            if (cancel.requested()) return OPENXML_ERR_CANCELLED;
            T local{};
            if (auto e = copy_and_check_extensible(&item<T>(s, i), s.elem_stride, local, cancel)) return e;
        }
        return OPENXML_OK;
    } else {
        if (!aligned(static_cast<const T*>(s.ptr)) || s.elem_stride < sizeof(T) || s.elem_stride % alignof(T) ||
            total > (256u << 20) || total > UINTPTR_MAX - reinterpret_cast<uintptr_t>(s.ptr))
            return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        if constexpr (!std::is_arithmetic_v<T>) {
            for (unsigned i = 0; i < s.len; ++i) {
                if (cancel.requested()) return OPENXML_ERR_CANCELLED;
                if (auto e = check(item<T>(s, i), cancel)) return e;
            }
        }
        return OPENXML_OK;
    }
}

thread_local ox::EnvAllocator* preflight_memory = nullptr;
struct ScopedPreflightMemory {
    ox::EnvAllocator* prev;
    explicit ScopedPreflightMemory(ox::EnvAllocator* next) noexcept
        : prev(preflight_memory) { preflight_memory = next; }
    ~ScopedPreflightMemory() { preflight_memory = prev; }
};

auto hash_text(const char* p, std::size_t n) noexcept -> uint64_t {
    uint64_t h = 0x9e3779b97f4a7c15ULL ^ (uint64_t(n) * 0xbf58476d1ce4e5b9ULL);
    while (n >= 8) {
        uint64_t w;
        std::memcpy(&w, p, 8);
        h ^= w;
        h *= 0x94d049bb133111ebULL;
        h ^= h >> 31;
        p += 8;
        n -= 8;
    }
    if (n) {
        uint64_t w = 0;
        std::memcpy(&w, p, n);
        h ^= w;
        h *= 0x94d049bb133111ebULL;
        h ^= h >> 31;
    }
    return h;
}

struct ValidatedStr {
    const char* ptr;
    uint32_t len;
    uint32_t hash32;
};

template<>
auto check_slice<openxml_cell_value_t>(openxml_slice_t s, ox::Cancel cancel) noexcept -> int {
    if (!ptr_pad_zero(s)) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!s.len) return OPENXML_OK;
    auto total = std::uint64_t(s.len) * s.elem_stride;
    if (!aligned(static_cast<const openxml_cell_value_t*>(s.ptr)) ||
        s.elem_stride < sizeof(openxml_cell_value_t) ||
        s.elem_stride % alignof(openxml_cell_value_t) ||
        total > (256u << 20) ||
        total > UINTPTR_MAX - reinterpret_cast<uintptr_t>(s.ptr))
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (cancel.requested()) return OPENXML_ERR_CANCELLED;
    if (s.len < 64u) {
        for (unsigned i = 0; i < s.len; ++i) {
            if (cancel.requested()) return OPENXML_ERR_CANCELLED;
            if (auto e = check(item<openxml_cell_value_t>(s, i), cancel)) return e;
        }
        return OPENXML_OK;
    }
    std::array<ValidatedStr, 256> small_cache{};
    std::optional<ox::Vec<ValidatedStr>> large_cache;
    ox::EnvAllocator* const memory = preflight_memory;
    ValidatedStr* table = small_cache.data();
    std::size_t mask = small_cache.size() - 1u;
    unsigned unique = 0;
    bool promoted = false;
    for (unsigned i = 0; i < s.len; ++i) {
        if (cancel.flag && (i & 63u) == 0 && cancel.requested()) return OPENXML_ERR_CANCELLED;
        auto& v = item<openxml_cell_value_t>(s, i);
        const auto str = v.text_or_formula;
        if (!ptr_pad_zero(str) || str.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        if (str.byte_len) {
            if (!str.ptr || str.byte_len > (64u << 20) ||
                UINTPTR_MAX - reinterpret_cast<uintptr_t>(str.ptr) < str.byte_len)
                return OPENXML_ERR_INVALID_ARGUMENT;
            if (str.byte_len <= 4096u) {
                const uint64_t h = hash_text(str.ptr, str.byte_len);
                const uint32_t h32 = static_cast<uint32_t>(h ^ (h >> 32));
                const std::size_t base = static_cast<std::size_t>(h);
                bool hit = false;
                std::size_t empty = mask + 1u;
                for (std::size_t p = 0; p < 4u; ++p) {
                    const std::size_t idx = (base + p) & mask;
                    const auto& slot = table[idx];
                    if (!slot.ptr) {
                        empty = idx;
                        break;
                    }
                    if (slot.hash32 == h32 && slot.len == str.byte_len &&
                        (slot.ptr == str.ptr || std::memcmp(slot.ptr, str.ptr, str.byte_len) == 0)) {
                        hit = true;
                        break;
                    }
                }
                if (!hit) {
                    if (int e = check(str, cancel)) return e;
                    const std::size_t dst = empty <= mask ? empty : ((base + 3u) & mask);
                    table[dst] = {str.ptr, str.byte_len, h32};
                    ++unique;
                    if (!promoted && unique == 128u) {
                        promoted = true;
                        if (memory) {
                            const std::size_t cap = std::clamp<std::size_t>(
                                std::bit_ceil(std::size_t(s.len)), 1024u, 32768u);
                            large_cache.emplace(*memory, Budget::staging);
                            if (large_cache->reserve(cap)) {
                                if (auto buf = large_cache->append_uninitialized(cap)) {
                                    std::memset(*buf, 0, cap * sizeof(ValidatedStr));
                                    const std::size_t new_mask = cap - 1u;
                                    for (const auto& entry : small_cache) {
                                        if (!entry.ptr) continue;
                                        const uint64_t eh = hash_text(entry.ptr, entry.len);
                                        const std::size_t ebase = static_cast<std::size_t>(eh);
                                        std::size_t target = (ebase + 3u) & new_mask;
                                        for (std::size_t p = 0; p < 4u; ++p) {
                                            const std::size_t idx = (ebase + p) & new_mask;
                                            if (!(*buf)[idx].ptr) {
                                                target = idx;
                                                break;
                                            }
                                        }
                                        (*buf)[target] = entry;
                                    }
                                    table = *buf;
                                    mask = new_mask;
                                }
                            }
                        }
                    }
                }
            } else {
                if (int e = check(str, cancel)) return e;
            }
        }
        if (v.kind >= 6 || v.error_code >= 8 || v.apply_style_xf >= 3)
            return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}

template<class T>
int validate_request(const void* input, uint32_t bytes, ox::Cancel cancel) noexcept {
    T local{};
    return copy_and_check_extensible(static_cast<const T*>(input), bytes, local, cancel);
}

template<size_t N> constexpr openxml_str_t literal(const char (&value)[N]) noexcept {
    openxml_str_t result{};
    result.ptr = value;
    result.byte_len = N - 1;
    return result;
}

struct Operation {
    openxml_operation_info_t info;
    int (*validate)(const void*, uint32_t, ox::Cancel) noexcept;
    bool enabled;
};
constexpr Operation operations[] = {
#include "generated/catalog.inc"
};

const Operation* lookup(uint32_t id) noexcept {
    auto it = std::lower_bound(std::begin(operations), std::end(operations), id,
                               [](const Operation& op, uint32_t key) { return op.info.op_id < key; });
    return it != std::end(operations) && it->info.op_id == id ? it : nullptr;
}

// Standalone validation is independent of the configured domains. Execution
// must additionally select the right handle and a compiled implementation.
int preflight(uint32_t id, bool write, const void* input, ox::Cancel cancel) noexcept {
    auto op = lookup(id);
    if (!op) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((op->info.mutates != 0) != write) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!op->enabled) return OPENXML_ERR_FEATURE_DISABLED;
    if (auto e = op->validate(input, UINT32_MAX, cancel)) return e;
    return op->info.available ? OPENXML_OK : OPENXML_ERR_UNSUPPORTED_REQUIRED;
}

template<class Req, class Handler>
int checked_query(const openxml_view_t* view, const void* p, openxml_result_t** out, QueryDiagnostic& err,
                  Handler handler) noexcept {
    Req local{};
    uint32_t caller_size{};
    if (int e = copy_extensible_prefix(static_cast<const Req*>(p), AbiMeta<Req>::min_size, local, caller_size))
        return e;
    return handler(view, &local, out, err);
}

template<class Req, class Handler>
int checked(openxml_doc_t* doc, uint32_t op, unsigned& phase, const void* p, void* out, Handler handler) noexcept {
    if (!aligned(static_cast<uint64_t*>(out))) return OPENXML_ERR_INVALID_ARGUMENT;
    Req local{};
    uint32_t caller_size{};
    if (int e = copy_extensible_prefix(static_cast<const Req*>(p), AbiMeta<Req>::min_size, local, caller_size))
        return e;
    phase = OPENXML_ERROR_PHASE_EXECUTION;
    auto& tape = *doc->log;
    if constexpr (std::is_same_v<Req, openxml_sheet_matrix_write_req_t>) {
        if (local.exec_mode == OPENXML_MATRIX_EXEC_MODE_DRY_RUN) return handler(*doc, local, out);
    }
    if (!tape.enabled) return handler(*doc, local, out);
    RecordedCommand next(doc->env.memory);
    if (!next.capture(op, local)) return OPENXML_ERR_BUDGET_EXCEEDED;
    if (auto r = tape.entries.push(std::move(next)); !r) return status(r.error());
    auto& entry = tape.entries[tape.entries.size()-1];
    doc->last_captured_blob = {};
    entry.result = handler(*doc, local, out);
    entry.revision = doc->revision;
    if constexpr (std::is_same_v<Req, openxml_cmd_package_add_image_resource_t>) {
        if (entry.result == OPENXML_OK &&
            (local.present_bits[0] & (UINT64_C(1) << 1)) != 0 &&
            !doc->last_captured_blob.bytes().empty()) {
            entry.pinned_payload = std::move(doc->last_captured_blob);
            auto* rec = static_cast<openxml_cmd_package_add_image_resource_t*>(const_cast<void*>(entry.request));
            rec->present_bits[0] = (rec->present_bits[0] & ~(UINT64_C(1) << 1)) | (UINT64_C(1) << 0);
            rec->path = {};
            rec->data.ptr = entry.pinned_payload.bytes().data();
            rec->data.len = static_cast<decltype(rec->data.len)>(entry.pinned_payload.bytes().size());
            rec->data.elem_stride = 1u;
        }
    }
    if constexpr (std::is_same_v<Req, openxml_cmd_word_merge_documents_t>) {
        if (entry.result == OPENXML_OK && !doc->last_captured_blob.bytes().empty()) {
            entry.pinned_payload = std::move(doc->last_captured_blob);
            auto* rec = static_cast<Req*>(const_cast<void*>(entry.request));
            rec->present_bits[0] = (rec->present_bits[0] & ~UINT64_C(2)) | 1;
            rec->source_path = {};
            rec->source_data.ptr = entry.pinned_payload.bytes().data();
            rec->source_data.len = static_cast<uint32_t>(entry.pinned_payload.bytes().size());
            rec->source_data.elem_stride = 1;
        }
    }
    if constexpr (std::is_same_v<Req, openxml_cmd_sheet_copy_sheet_t>) {
        if (entry.result == OPENXML_OK &&
            (local.present_bits[0] & (UINT64_C(1) << 3)) != 0 &&
            !doc->last_captured_blob.bytes().empty()) {
            entry.pinned_payload = std::move(doc->last_captured_blob);
            auto* rec = static_cast<openxml_cmd_sheet_copy_sheet_t*>(const_cast<void*>(entry.request));
            rec->present_bits[0] = (rec->present_bits[0] & ~(UINT64_C(1) << 3)) | (UINT64_C(1) << 2);
            rec->source_path = {};
            rec->source_data.ptr = entry.pinned_payload.bytes().data();
            rec->source_data.len = static_cast<decltype(rec->source_data.len)>(entry.pinned_payload.bytes().size());
            rec->source_data.elem_stride = 1u;
        }
    }
    if constexpr (std::is_same_v<Req, openxml_cmd_deck_add_ole_object_t> ||
                  std::is_same_v<Req, openxml_cmd_deck_add_av_media_t> ||
                  std::is_same_v<Req, openxml_cmd_word_add_ole_object_t>) {
        if (entry.result == OPENXML_OK &&
            (local.present_bits[0] & (UINT64_C(1) << 1)) != 0 &&
            !doc->last_captured_blob.bytes().empty()) {
            entry.pinned_payload = std::move(doc->last_captured_blob);
            auto* rec = static_cast<Req*>(const_cast<void*>(entry.request));
            rec->present_bits[0] = (rec->present_bits[0] & ~(UINT64_C(1) << 1)) | (UINT64_C(1) << 0);
            rec->path = {};
            rec->data.ptr = entry.pinned_payload.bytes().data();
            rec->data.len = static_cast<decltype(rec->data.len)>(entry.pinned_payload.bytes().size());
            rec->data.elem_stride = 1u;
        }
    }
    doc->last_captured_blob = {};
    auto result = entry.result;
    if (result == OPENXML_ERR_CANCELLED || result == OPENXML_ERR_BUDGET_EXCEEDED)
        tape.entries.truncate(tape.entries.size()-1);
    return result;
}


int package_set_core_properties(openxml_doc_t& doc, const openxml_cmd_package_set_core_properties_t& r, void* out) noexcept {
    ox::CorePropertiesPatch patch{};
    patch.mask = static_cast<uint32_t>(r.present_bits[0] & 0x7Fu);
    if (patch.mask & (1u << 0)) patch.title = text(r.title);
    if (patch.mask & (1u << 1)) patch.subject = text(r.subject);
    if (patch.mask & (1u << 2)) patch.creator = text(r.creator);
    if (patch.mask & (1u << 3)) patch.keywords = text(r.keywords);
    if (patch.mask & (1u << 4)) patch.description = text(r.description);
    if (patch.mask & (1u << 5)) patch.category = text(r.category);
    if (patch.mask & (1u << 6)) patch.revision = text(r.revision);
    auto updated = doc.set_core_properties(doc.active_writer, patch, doc.cancel);
    if (!updated) return status(updated.error());
    const uint32_t changed = static_cast<uint32_t>(std::min<uint64_t>(*updated, UINT32_MAX));
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, changed, 0};
    return OPENXML_OK;
}

int package_remove_personal_info(openxml_doc_t& doc, const openxml_cmd_package_remove_personal_info_t& r, void* out) noexcept {
    const bool has_author = (r.present_bits[0] & 1u) != 0;
    ox::CleanupSummary summary{};
    if (auto e = status(doc.remove_personal_info(doc.active_writer, text(r.anonymized_author), has_author, summary, doc.cancel)))
        return e;
    const uint32_t changed = static_cast<uint32_t>(std::min<uint64_t>(summary.removed_items, UINT32_MAX));
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, changed, 0};
    return OPENXML_OK;
}

int package_remove_comments(openxml_doc_t& doc, const openxml_cmd_package_remove_comments_t&, void* out) noexcept {
    ox::CleanupSummary summary{};
    if (auto e = status(doc.remove_comments(doc.active_writer, summary, doc.cancel))) return e;
    const uint32_t changed = static_cast<uint32_t>(std::min<uint64_t>(summary.removed_items, UINT32_MAX));
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, changed, 0};
    return OPENXML_OK;
}

int package_write_part_xml(openxml_doc_t& doc, const openxml_cmd_package_write_part_xml_t& r, void* out) noexcept {
    ox::WritePartXmlOptions opts{};
    opts.has_expected_sha256 = (r.present_bits[0] & (UINT64_C(1) << 0)) != 0;
    if (opts.has_expected_sha256) opts.expected_sha256 = text(r.expected_sha256);
    opts.allow_opc_metadata = (r.present_bits[0] & (UINT64_C(1) << 1)) != 0 &&
                              r.allow_opc_metadata == OPENXML_TRIBOOL_YES;
    opts.validate = (r.present_bits[0] & (UINT64_C(1) << 2)) != 0 &&
                    r.validate == OPENXML_TRIBOOL_YES;
    if (auto e = status(doc.write_part_xml(doc.active_writer, text(r.part_uri), text(r.xml), opts, doc.cancel)))
        return e;
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, 1, 0};
    return OPENXML_OK;
}

int package_add_image_resource(openxml_doc_t& doc, const openxml_cmd_package_add_image_resource_t& r, void* out) noexcept {
    ox::AddImageOptions opts{};
    const auto bits = r.present_bits[0];
    opts.has_data = (bits & (UINT64_C(1) << 0)) != 0;
    opts.has_path = (bits & (UINT64_C(1) << 1)) != 0;
    opts.has_mime_type = (bits & (UINT64_C(1) << 2)) != 0;
    opts.has_name = (bits & (UINT64_C(1) << 3)) != 0;
    if (opts.has_data) {
        if (r.data.elem_stride == 1) {
            opts.data = {static_cast<const std::byte*>(r.data.ptr), r.data.len};
        } else {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
    }
    if (opts.has_path) opts.path = text(r.path);
    if (opts.has_mime_type) opts.mime_type = text(r.mime_type);
    if (opts.has_name) opts.name = text(r.name);
    ox::AddImageResult result{};
    if (auto e = status(doc.add_image_resource(doc.active_writer, opts, result, doc.cancel)))
        return e;
    if (doc.log && doc.log->enabled && opts.has_path) {
        doc.last_captured_blob = std::move(result.captured_bytes);
    }
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, result.deduplicated ? 0u : 1u, 0};
    return OPENXML_OK;
}

int dispatch(openxml_doc_t* doc, uint32_t op_id, const void* req, void* out_receipt, unsigned& phase) noexcept {
    ScopedPreflightMemory scope(&doc->env.memory);
    if (auto e = preflight(op_id, true, req, doc->cancel)) return e;
    switch (op_id) {
#include "generated/dispatch.inc"
    default: return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    }
}
} // namespace

int ox::abi::validate_text(openxml_str_t value) noexcept { return check(value); }

extern "C" {
uint32_t openxml_operation_count(void) { return static_cast<uint32_t>(std::size(operations)); }
const openxml_operation_info_t* openxml_operation_at(uint32_t index) {
    return index < std::size(operations) ? &operations[index].info : nullptr;
}
int32_t openxml_cmd_validate(uint32_t op_id, const void* req, uint32_t request_bytes) {
    auto op = lookup(op_id);
    return op ? op->validate(req, request_bytes, {}) : OPENXML_ERR_UNSUPPORTED_REQUIRED;
}

int32_t openxml_env_create(const openxml_env_options_t* options, openxml_env_t** out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    ox::Limits limits;
    limits.fill(256u << 20);
    if (options) {
        openxml_env_options_t copy{};
        if (int e = copy_and_check_extensible(options, UINT32_MAX, copy)) return e;
        if (copy.present_bits[0] & ((UINT64_C(1) << 7) | (UINT64_C(1) << 8)))
            return OPENXML_ERR_FEATURE_DISABLED;
        uint64_t inputs[] = {copy.shared_baseline, copy.private_chunks, copy.undo, copy.staging,
                             copy.decompress, copy.pinned_views, copy.blob_leases};
        for (unsigned i = 0; i < limits.size(); ++i) {
            if (!(copy.present_bits[0] & (UINT64_C(1) << i))) continue;
            if (inputs[i] > SIZE_MAX) return OPENXML_ERR_INVALID_ARGUMENT;
            limits[i] = static_cast<size_t>(inputs[i]);
        }
    }
    if (!ox::Environment::initialize()) return OPENXML_ERR_FEATURE_DISABLED;
    using Root = Node<openxml_env_t>;
    // Environment accounts are cache-line aligned even on platforms where
    // malloc only promises max_align_t.
#ifdef _WIN32
    auto mem = static_cast<Root*>(_aligned_malloc(sizeof(Root), alignof(Root)));
#else
    auto mem = static_cast<Root*>(std::aligned_alloc(alignof(Root), sizeof(Root)));
#endif
    if (!mem) return OPENXML_ERR_BUDGET_EXCEEDED;
    auto node = std::construct_at(mem, Budget::shared_baseline, limits);
    ++registry.environments;
    if ((*out = node->publish())) return OPENXML_OK;
    node->drop();
    return OPENXML_ERR_BUDGET_EXCEEDED;
}

int32_t openxml_cmd_exec_cancelable(openxml_doc_t* key, openxml_tx_t* tx, uint32_t op_id,
                                    const void* req, void* out_receipt, openxml_error_t** out_err,
                                    const openxml_cancel_t* cancel) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin doc(key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    return exec_document_command(*doc, tx, op_id, req, out_receipt, out_err, cancel, nullptr, key);
}

} // extern "C"

constexpr bool has_external_side_effect(uint32_t op_id) noexcept {
    return op_id == OPENXML_OP_SHEET_CELLS_STREAM_WRITE;
}

int ox::abi::exec_document_command(openxml_doc_t& doc_ref, openxml_tx_t* tx, uint32_t op_id,
                                   const void* req, void* out_receipt, openxml_error_t** out_err,
                                   const openxml_cancel_t* cancel,
                                   SessionExecContext* session_ctx, [[maybe_unused]] openxml_doc_t* public_key) noexcept {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    openxml_doc_t* doc = &doc_ref;
    Pin transaction(tx);
    Cancellation token(cancel, doc->env);
    std::unique_lock lock(doc->gate);
    unsigned phase = OPENXML_ERROR_PHASE_PREFLIGHT;
    auto execute = [&](openxml_doc_t& draft, ox::HybridTxEngine* tx_writer) {
        if (int e = token.check()) return e;
        if (!req || !out_receipt) return OPENXML_ERR_INVALID_ARGUMENT;
#if OPENXML_ENABLE_WORD
        // Anchored and tracked adds are handled by edit_word_text itself.
        if (tx_writer && op_id != OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH)
            if (auto r = tx_writer->flush_paragraphs(draft, token.get()); !r) return status(r.error());
#endif
        draft.cancel = token.get();
        draft.active_writer = tx_writer;
        auto result = dispatch(&draft, op_id, req, out_receipt, phase);
        draft.active_writer = nullptr;
        draft.cancel = {};
        return result;
    };
    int code{};
    const uint32_t claim = doc->live_claim.load(std::memory_order_acquire);
    if (!session_ctx && claim == 2u) code = OPENXML_ERR_DOC_DETACHED;
    else if (!session_ctx && claim == 1u) code = OPENXML_ERR_TX_CONFLICT;
    else if (!doc->writer.readable()) code = OPENXML_ERR_DOC_QUARANTINED;
    else if (session_ctx && session_ctx->precheck &&
             (code = session_ctx->precheck(session_ctx->precheck_ctx, *doc, doc->revision))) {
        // Session fence or permission check failed atomically under doc->gate.
    } else if (tx) {
        if (!transaction || !owns(*doc, *transaction)) code = OPENXML_ERR_STALE_LOCATOR;
        else if (doc->writer.state() != ox::WriteState::Editing) code = OPENXML_ERR_TX_CONFLICT;
        else if (has_external_side_effect(op_id)) code = OPENXML_ERR_TX_CONFLICT;
        else {
            code = execute(*transaction->draft, &doc->writer);
            if (code) {
                code = transaction->abort(code);
                // An enclosing transaction aborts as a unit, even after a
                // successful prefix in its private draft.
                if (phase == OPENXML_ERROR_PHASE_EXECUTION && op_id == OPENXML_OP_SHEET_CELLS_WRITE_MATRIX) {
                    auto& receipt = *static_cast<openxml_matrix_write_receipt_t*>(out_receipt);
                    receipt.processed = 0;
                    receipt.revision = doc->revision;
                    receipt.status = code;
                }
            }
        }
    } else if (has_external_side_effect(op_id)) {
        // The handler only emits a new archive. Its rename is the commit point:
        // do not run document prepare/rollback or sample cancellation afterwards.
        if (!doc->writer.writable()) code = OPENXML_ERR_READ_ONLY;
        else if (doc->writer.state() != ox::WriteState::Ready || doc->revision == UINT64_MAX)
            code = OPENXML_ERR_TX_CONFLICT;
        else {
            const auto start = doc->recorder.entries.size();
#if OPENXML_ENABLE_SHEET
            SheetExportContext pending{lock, {}};
            openxml_doc_t isolated(doc->env);
            isolated.revision = doc->revision;
            isolated.log = &doc->recorder;
            isolated.sheet_export = &pending;
            if (auto reserved = doc->writer.reserve_export(); !reserved) code = status(reserved.error());
            else {
                code = execute(isolated, nullptr);
                // The handler returns with the gate reacquired and the temporary
                // archive closed. No fallible bookkeeping follows publication.
                if (!code && (doc->writer.state() != ox::WriteState::Publishing ||
                              doc->revision != isolated.revision || !doc->writer.writable()))
                    code = OPENXML_ERR_TX_CONFLICT;
                if (!code && public_key && !Pin<openxml_doc_t>(public_key)) code = OPENXML_ERR_DOC_DETACHED;
                if (!code && session_ctx && session_ctx->precheck)
                    code = session_ctx->precheck(session_ctx->precheck_ctx, *doc, doc->revision);
                if (!code) code = status(pending.archive.commit(token.get()));
                doc->writer.release_export();
                if (code) doc->recorder.entries.truncate(start);
                else {
                    finish_log(*doc, start);
                    *static_cast<openxml_edit_receipt_t*>(out_receipt) = pending.receipt;
                }
            }
#else
            code = execute(*doc, nullptr);
            if (code) doc->recorder.entries.truncate(start);
#endif
        }
    } else {
        openxml_doc_t draft(doc->env);
        auto start = doc->recorder.entries.size();
        draft.log = &doc->recorder;
        code = status(doc->writer.begin(*doc, draft, 0));
        if (!code) {
            code = execute(draft, nullptr);
            // Only incremental matrix writes may publish a valid prefix on failure;
            // all other failures (including cancelled/budget errors) roll back atomically.
            bool allow_partial_commit = false;
            if (code && phase == OPENXML_ERROR_PHASE_EXECUTION &&
                op_id == OPENXML_OP_SHEET_CELLS_WRITE_MATRIX &&
                code != OPENXML_ERR_CANCELLED && code != OPENXML_ERR_BUDGET_EXCEEDED &&
                draft.revision != doc->revision) {
                openxml_sheet_matrix_write_req_t mreq{};
                uint32_t mreq_size{};
                if (copy_extensible_prefix(static_cast<const openxml_sheet_matrix_write_req_t*>(req),
                                           AbiMeta<openxml_sheet_matrix_write_req_t>::min_size,
                                           mreq, mreq_size) == OPENXML_OK) {
                    const auto* mrec = static_cast<const openxml_matrix_write_receipt_t*>(out_receipt);
                    allow_partial_commit = (mreq.exec_mode == OPENXML_MATRIX_EXEC_MODE_INCREMENTAL &&
                                            mrec->processed > 0);
                }
            }
            if (code && !allow_partial_commit) {
                (void)doc->writer.restore(*doc);
                doc->recorder.entries.truncate(start);
                if (phase == OPENXML_ERROR_PHASE_EXECUTION &&
                    op_id == OPENXML_OP_SHEET_CELLS_WRITE_MATRIX) {
                    auto& receipt = *static_cast<openxml_matrix_write_receipt_t*>(out_receipt);
                    receipt.processed = 0;
                    receipt.revision = doc->revision;
                    receipt.status = code;
                }
            } else {
                // Tracking belongs to the claim, never to a cloned or exchanged root.
                const auto before = doc->revision;
                int pending = status(doc->writer.prepare(*doc, draft, token.get(), claim != 0));
                if (!pending) pending = status(doc->writer.publish(*doc, draft, 0));
                if (pending) {
                    doc->recorder.entries.truncate(start);
                    code = pending;
                    if (op_id == OPENXML_OP_SHEET_CELLS_WRITE_MATRIX) {
                        auto& receipt = *static_cast<openxml_matrix_write_receipt_t*>(out_receipt);
                        receipt.processed = 0;
                        receipt.revision = doc->revision;
                        receipt.status = code;
                    }
                } else {
                    finish_log(*doc, start);
                    if (session_ctx && doc->revision != before)
                        session_ctx->committed_revision = doc->revision;
                    // Multi-write handlers bump draft.revision per part; publish folds them into one revision.
                    if (phase == OPENXML_ERROR_PHASE_EXECUTION) {
                        if (op_id == OPENXML_OP_SHEET_CELLS_WRITE_MATRIX) {
                            static_cast<openxml_matrix_write_receipt_t*>(out_receipt)->revision = doc->revision;
                        } else {
                            static_cast<openxml_edit_receipt_t*>(out_receipt)->revision = doc->revision;
                        }
                    }
                }
            }
        }
    }
    return report(doc->env, code, op_id, phase, phase ? "/doc/command" : "/doc/request", out_err);
}

extern "C" {

int32_t openxml_cmd_exec(openxml_doc_t* doc, openxml_tx_t* tx, uint32_t op_id,
                         const void* req, void* out_receipt, openxml_error_t** out_err) {
    return openxml_cmd_exec_cancelable(doc, tx, op_id, req, out_receipt, out_err, nullptr);
}

int32_t openxml_doc_replay(const openxml_doc_t* source, openxml_doc_t** out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    Pin doc(source);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    std::lock_guard lock(doc->gate);
    if (!doc->writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
    if (doc->writer.state() != ox::WriteState::Ready) return OPENXML_ERR_TX_CONFLICT;
    if (!doc->recorder.enabled) return OPENXML_ERR_FEATURE_DISABLED;
    openxml_doc_t* dest{};
    if (int e = acquire(doc->env, Budget::shared_baseline, &dest, doc->env)) return e;
    Pin target(dest);
    target->recorder.enabled = false;
    if (doc->source) {
        if (auto r = target->open_package(doc->source.bytes(), doc->source_flat, doc->fragment, {}); !r) {
            revoke(dest);
            return status(r.error());
        }
    }
    for (size_t i = 0; i < doc->recorder.entries.size(); ++i) {
        auto& step = doc->recorder.entries[i];
        union { openxml_edit_receipt_t edit; openxml_matrix_write_receipt_t matrix; } receipt{};
        unsigned phase{};
        int e = step.uri ? status(target->write_raw_xml(nullptr, step.uri.text(), step.xml.text())) :
                has_external_side_effect(step.op) ? step.result :
                dispatch(&*target, step.op, step.request, &receipt, phase);
        if (e != step.result || target->revision != step.revision) {
            revoke(dest);
            return e ? e : OPENXML_ERR_STALE_LOCATOR;
        }
        if (step.published != UINT64_MAX) target->revision = step.published;
    }
    *out = dest;
    return OPENXML_OK;
}

// The generated dispatcher passes one per-call diagnostic to every query.

} // extern "C"

static int package_get_core_properties(const openxml_view_t* view, const openxml_cmd_package_get_core_properties_t*,
                                       openxml_result_t** out_result, QueryDiagnostic& diag) {
    if (!out_result) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    auto& env = view->env;
    ox::CoreProperties props{};
    if (auto e = status(view->snapshot.image().get_core_properties(props))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    auto emit = [&](Text key, const ox::Blob& b) {
        if (!b.text().empty()) tree.add_text(root, key, b.text());
    };
    emit("title", props.title);
    emit("subject", props.subject);
    emit("creator", props.creator);
    emit("keywords", props.keywords);
    emit("description", props.description);
    emit("category", props.category);
    emit("revision", props.revision);
    emit("last_modified_by", props.last_modified_by);
    emit("created", props.created);
    emit("modified", props.modified);
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out_result, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, view->snapshot.image().revision);
    }, env);
}

static int package_scan_placeholders(const openxml_view_t* view, const openxml_cmd_package_scan_placeholders_t* req,
                                     openxml_result_t** out_result, QueryDiagnostic& diag) {
    if (!out_result) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    auto& env = view->env;
    const Text open_delim = (req->present_bits[0] & 1u) ? text(req->open_delimiter) : Text("{{");
    const Text close_delim = (req->present_bits[0] & 2u) ? text(req->close_delimiter) : Text("}}");
    ox::Vec<ox::PlaceholderMatch> matches(env.memory, Budget::staging);
    if (auto e = status(view->snapshot.image().scan_placeholders(open_delim, close_delim, matches))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "count", static_cast<int64_t>(matches.size()));
    const uint32_t arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "placeholders");
    for (std::size_t i = 0; i < matches.size(); ++i) {
        const uint32_t item_idx = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(item_idx, "key", matches[i].key.text());
        tree.add_text(item_idx, "full_match", matches[i].full_match.text());
        tree.add_text(item_idx, "location", matches[i].location.text());
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out_result, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, view->snapshot.image().revision);
    }, env);
}

static const char* validation_code_name(uint32_t code) noexcept {
    switch (code) {
    case 1: return "missing_attribute";
    case 2: return "bad_value";
    case 3: return "missing_child";
    case 4: return "duplicate_child";
    case 5: return "out_of_order";
    case 6: return "bad_root";
    default: return "unknown";
    }
}

static int package_validate(const openxml_view_t* view, const openxml_cmd_package_validate_t* req,
                            openxml_result_t** out_result, QueryDiagnostic& diag) {
    if (!out_result) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();

    Text scope = "all";
    bool introduced_only = false;
    if (req->present_bits[0] & (UINT64_C(1) << 0)) {
        const Text raw = text(req->scope);
        if (raw == "all" || raw == "full" || raw == "package" || raw == "opc" || raw == "schema" || raw == "current") {
            scope = raw;
        } else if (raw == "introduced") {
            scope = "introduced";
            introduced_only = true;
        } else {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
    }
    const unsigned max_errors = (req->present_bits[0] & (UINT64_C(1) << 1))
        ? std::min<unsigned>(req->max_errors, 4096u)
        : 100u;
    const bool fail_on_error = (req->present_bits[0] & (UINT64_C(1) << 2)) != 0 &&
                               req->fail_on_error == OPENXML_TRIBOOL_YES;

    struct Collector {
        ox::Vec<ox::ValidationIssue> items;
        bool introduced_only{};
        bool ok{true};
        explicit Collector(ox::Environment& e, bool intro) noexcept
            : items(e.memory, Budget::staging), introduced_only(intro) {}
    } collector(env, introduced_only);

    ox::ValidationReport report{};
    report.context = &collector;
    report.capacity = max_errors;
    report.emit = [](void* ctx, unsigned, ox::ValidationIssue issue) noexcept {
        auto* c = static_cast<Collector*>(ctx);
        if (!c->ok) return;
        if (c->introduced_only && !issue.introduced) return;
        if (!c->items.push(issue)) c->ok = false;
    };
    if (auto e = status(doc.validate(report))) return e;
    if (!collector.ok) return OPENXML_ERR_BUDGET_EXCEEDED;

    const uint64_t relevant_errors = introduced_only ? report.introduced : report.current;
    if (fail_on_error && relevant_errors > 0) return OPENXML_ERR_VALIDATION;

    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_bool(root, "valid", relevant_errors == 0);
    tree.add_text(root, "scope", scope);
    tree.add_int(root, "error_count", static_cast<int64_t>(relevant_errors));
    tree.add_int(root, "current_count", static_cast<int64_t>(report.current));
    tree.add_int(root, "historical_count", static_cast<int64_t>(report.historical));
    tree.add_int(root, "introduced_count", static_cast<int64_t>(report.introduced));
    tree.add_bool(root, "truncated", relevant_errors > collector.items.size());
    const uint32_t arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "errors");
    for (std::size_t i = 0; i < collector.items.size(); ++i) {
        const auto& issue = collector.items[i];
        const uint32_t obj = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(obj, "part_uri", doc.part_uri_at(issue.part));
        tree.add_int(obj, "code", static_cast<int64_t>(issue.code));
        tree.add_text(obj, "code_name", validation_code_name(issue.code));
        tree.add_int(obj, "path_hash", static_cast<int64_t>(issue.path));
        tree.add_int(obj, "occurrence", static_cast<int64_t>(issue.occurrence));
        tree.add_bool(obj, "introduced", issue.introduced);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out_result, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

static int package_list_parts(const openxml_view_t* view, const openxml_cmd_package_list_parts_t* req,
                              openxml_result_t** out_result, QueryDiagnostic& diag) {
    if (!out_result) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    const Text prefix = (req->present_bits[0] & (UINT64_C(1) << 0)) ? text(req->prefix) : Text{};
    const Text ct_filter = (req->present_bits[0] & (UINT64_C(1) << 1)) ? text(req->content_type_contains) : Text{};
    ox::Vec<ox::PartInfo> parts(env.memory, Budget::staging);
    if (auto e = status(doc.list_parts(prefix, ct_filter, parts))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "count", static_cast<int64_t>(parts.size()));
    const uint32_t arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "parts");
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const uint32_t obj = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(obj, "uri", parts[i].uri);
        tree.add_text(obj, "content_type", parts[i].content_type);
        tree.add_int(obj, "size_bytes", static_cast<int64_t>(parts[i].size_bytes));
        tree.add_int(obj, "generation", static_cast<int64_t>(parts[i].generation));
        tree.add_bool(obj, "compressed", parts[i].compressed);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out_result, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

static int package_read_part_xml(const openxml_view_t* view, const openxml_cmd_package_read_part_xml_t* req,
                                 openxml_result_t** out_result, QueryDiagnostic& diag) {
    if (!out_result) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    const uint64_t max_bytes = (req->present_bits[0] & (UINT64_C(1) << 0)) ? req->max_bytes : (UINT64_C(1) << 20);
    ox::PartXmlContent content{};
    if (auto e = status(doc.read_part_xml(text(req->part_uri), max_bytes, content))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_text(root, "part_uri", content.uri.text());
    tree.add_text(root, "content_type", content.content_type.text());
    tree.add_text(root, "sha256", Text(content.sha256.data(), content.sha256.size()));
    tree.add_int(root, "byte_length", static_cast<int64_t>(content.total_bytes));
    tree.add_int(root, "returned_bytes", static_cast<int64_t>(content.xml.bytes().size()));
    tree.add_bool(root, "truncated", content.truncated);
    tree.add_text(root, "xml", content.xml.text());
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out_result, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

static bool is_hex_digit(char c) noexcept {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static char lower_hex(char c) noexcept {
    return (c >= 'A' && c <= 'F') ? static_cast<char>(c + ('a' - 'A')) : c;
}

bool ox::abi::is_valid_sha256_hex(ox::Text s) noexcept {
    if (s.size() != 64u) return false;
    for (char c : s) {
        if (!is_hex_digit(c)) return false;
    }
    return true;
}

bool ox::abi::sha256_hex_equal(ox::Text a, ox::Text b) noexcept {
    if (a.size() != 64u || b.size() != 64u) return false;
    for (std::size_t i = 0; i < 64u; ++i) {
        if (lower_hex(a[i]) != lower_hex(b[i])) return false;
    }
    return true;
}

int ox::abi::materialize_live_patch_intent(const openxml_view_t& view, ox::Text host_token,
                                           uint64_t base_revision, ox::Text expected_selection_hash,
                                           ox::Text target_part_uri, bool require_base_hash_match,
                                           const ox::Sha256Hex* anchored_base_hash,
                                           openxml_live_patch_info_t* out_info,
                                           openxml_blob_lease_t** out_payload,
                                           openxml_result_t** out_result,
                                           ox::Cancel cancel, ox::Sha256Hex* target_sha,
                                           unsigned* phase) noexcept {
    if (out_payload) *out_payload = nullptr;
    if (out_result) *out_result = nullptr;
    if (out_info) {
        *out_info = {};
        out_info->hdr.struct_size = sizeof(*out_info);
    }
    if (!is_valid_sha256_hex(expected_selection_hash)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (cancel.requested()) return OPENXML_ERR_CANCELLED;
    auto& env = view.env;
    const auto& doc = view.snapshot.image();
    if (base_revision > doc.revision) return OPENXML_ERR_HOST_FENCE_CONFLICT;

    auto current_sha_res = doc.canonical_range_sha256(target_part_uri, cancel);
    if (!current_sha_res) return status(current_sha_res.error());
    const Text current_sha(current_sha_res->data(), current_sha_res->size());

    ox::Sha256Hex base_sha{};
    bool has_base_sha = false;
    if (anchored_base_hash) {
        const Text anchored(anchored_base_hash->data(), anchored_base_hash->size());
        if (!sha256_hex_equal(expected_selection_hash, anchored)) return OPENXML_ERR_HOST_FENCE_CONFLICT;
        base_sha = *anchored_base_hash;
        has_base_sha = true;
    } else if (base_revision == doc.revision) {
        if (!sha256_hex_equal(expected_selection_hash, current_sha)) return OPENXML_ERR_HOST_FENCE_CONFLICT;
        base_sha = *current_sha_res;
        has_base_sha = true;
    } else {
        auto recorded = doc.base_canonical_sha256(base_revision, base_sha, cancel);
        if (!recorded) return status(recorded.error());
        if (*recorded) {
            if (!sha256_hex_equal(expected_selection_hash, {base_sha.data(), base_sha.size()}))
                return OPENXML_ERR_HOST_FENCE_CONFLICT;
            has_base_sha = true;
        } else if (require_base_hash_match) {
            return OPENXML_ERR_HOST_FENCE_CONFLICT;
        }
    }

    const auto changes = view.snapshot.changes(base_revision);
    uint32_t patch_kind = OPENXML_LIVE_PATCH_KIND_NONE;
    if (base_revision != doc.revision && changes.scope != ox::ChangeScope::None) {
        if (doc.fragment) {
            patch_kind = OPENXML_LIVE_PATCH_KIND_REPLACE_FRAGMENT_FLAT_OPC;
        } else if (changes.scope == ox::ChangeScope::Parts && !changes.parts.empty()) {
            patch_kind = OPENXML_LIVE_PATCH_KIND_REPLACE_XML_PARTS;
        } else {
            patch_kind = OPENXML_LIVE_PATCH_KIND_RELOAD_DOCUMENT;
        }
    }

    const Text patch_kind_name =
        patch_kind == OPENXML_LIVE_PATCH_KIND_NONE ? Text("none") :
        patch_kind == OPENXML_LIVE_PATCH_KIND_REPLACE_FRAGMENT_FLAT_OPC ? Text("replace_fragment_flat_opc") :
        patch_kind == OPENXML_LIVE_PATCH_KIND_REPLACE_XML_PARTS ? Text("replace_xml_parts") :
        Text("reload_document");
    const Text scope_name =
        changes.scope == ox::ChangeScope::None ? Text("none") :
        changes.scope == ox::ChangeScope::Parts ? Text("parts") :
        Text("document");

    ox::Blob payload_blob;
    uint64_t payload_bytes = 0;
    if (patch_kind == OPENXML_LIVE_PATCH_KIND_REPLACE_FRAGMENT_FLAT_OPC) {
        auto flat = doc.save_flat(cancel);
        if (!flat) return status(flat.error());
        payload_blob = std::move(*flat);
        payload_bytes = payload_blob.bytes().size();
    } else if (patch_kind == OPENXML_LIVE_PATCH_KIND_REPLACE_XML_PARTS) {
        if (changes.parts.size() == 1u) {
            auto single = doc.part(changes.parts[0].uri, cancel);
            if (!single) return status(single.error());
            payload_blob = std::move(*single);
            payload_bytes = payload_blob.bytes().size();
        } else if (out_payload) {
            auto pkg = doc.fragment ? doc.save_flat(cancel) : doc.save_zip(cancel);
            if (!pkg) return status(pkg.error());
            payload_blob = std::move(*pkg);
            payload_bytes = payload_blob.bytes().size();
        }
    } else if (patch_kind == OPENXML_LIVE_PATCH_KIND_RELOAD_DOCUMENT && out_payload) {
        auto pkg = doc.fragment ? doc.save_flat(cancel) : doc.save_zip(cancel);
        if (!pkg) return status(pkg.error());
        payload_blob = std::move(*pkg);
        payload_bytes = payload_blob.bytes().size();
    }

    openxml_blob_lease_t* leased_payload = nullptr;
    if (out_payload && patch_kind != OPENXML_LIVE_PATCH_KIND_NONE && payload_bytes > 0) {
        if (int e = lease(env, payload_blob, &leased_payload)) return e;
    }

    openxml_result_t* built_result = nullptr;
    if (out_result) {
        constexpr std::size_t kMaxInlineBytes = 512u * 1024u;
        ValueTreeBuilder tree(env, phase);
        const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(root, "patch_kind", patch_kind_name);
        tree.add_text(root, "change_scope", scope_name);
        tree.add_text(root, "host_token", host_token);
        tree.add_int(root, "base_revision", static_cast<int64_t>(base_revision));
        tree.add_int(root, "target_revision", static_cast<int64_t>(doc.revision));
        tree.add_text(root, "base_canonical_sha256",
                      has_base_sha ? Text(base_sha.data(), base_sha.size()) : expected_selection_hash);
        tree.add_text(root, "target_canonical_sha256", current_sha);
        tree.add_bool(root, "fence_verified", has_base_sha);
        tree.add_bool(root, "is_fragment", doc.fragment);
        tree.add_int(root, "changed_part_count", static_cast<int64_t>(changes.parts.size()));
        tree.add_int(root, "payload_bytes", static_cast<int64_t>(payload_bytes));
        if (patch_kind == OPENXML_LIVE_PATCH_KIND_REPLACE_FRAGMENT_FLAT_OPC && payload_bytes <= kMaxInlineBytes) {
            tree.add_text(root, "flat_opc_xml", payload_blob.text());
        }
        const uint32_t parts_arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "changed_parts");
        for (std::size_t i = 0; i < changes.parts.size() && tree.ok; ++i) {
            if (cancel.requested()) {
                if (leased_payload) revoke(leased_payload);
                return OPENXML_ERR_CANCELLED;
            }
            const auto& ch = changes.parts[i];
            const uint32_t po = tree.add_node(parts_arr, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_text(po, "uri", ch.uri);
            tree.add_int(po, "generation", static_cast<int64_t>(ch.generation));
            tree.add_int(po, "kind", static_cast<int64_t>(static_cast<uint32_t>(ch.kind)));
            auto pb = doc.part(ch.uri, cancel);
            if (pb) {
                const auto psha = ox::sha256(pb->bytes());
                tree.add_text(po, "sha256", Text(psha.data(), psha.size()));
                tree.add_int(po, "byte_length", static_cast<int64_t>(pb->bytes().size()));
                if ((ch.uri.ends_with(".xml") || ch.uri.ends_with(".rels")) && pb->bytes().size() <= kMaxInlineBytes) {
                    tree.add_text(po, "xml", pb->text());
                }
            }
        }
        if (!tree.ok) {
            if (leased_payload) revoke(leased_payload);
            return tree.error;
        }
        const int mat = acquire_initialized(env, Budget::blob_leases, &built_result, [&](openxml_result_t& result) -> int {
            return tree.materialize(result, doc.revision);
        }, env);
        if (mat != OPENXML_OK) {
            if (leased_payload) revoke(leased_payload);
            return mat;
        }
    }

    if (out_info) {
        out_info->hdr.struct_size = sizeof(*out_info);
        out_info->hdr.abi_minor = OPENXML_ABI_MINOR;
        out_info->base_revision = base_revision;
        out_info->target_revision = doc.revision;
        out_info->payload_bytes = payload_bytes;
        out_info->patch_kind = patch_kind;
        out_info->change_scope = static_cast<uint32_t>(changes.scope);
        out_info->changed_part_count = static_cast<uint32_t>(changes.parts.size());
        out_info->fence_verified = has_base_sha ? 1u : 0u;
        out_info->present_bits[0] = UINT64_C(0x7F);
    }
    if (target_sha) *target_sha = *current_sha_res;
    if (out_payload) *out_payload = leased_payload;
    if (out_result) *out_result = built_result;
    return OPENXML_OK;
}

static int package_live_patch_intent(const openxml_view_t* view, const openxml_cmd_package_patch_intent_t* req,
                                     openxml_result_t** out_result, QueryDiagnostic& diag) {
    if (!out_result) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!view->snapshot.image().packaged()) return OPENXML_ERR_INVALID_ARGUMENT;
    return materialize_live_patch_intent(*view, text(req->host_token), req->expected_revision,
                                         text(req->selection_hash), {}, false, nullptr,
                                         nullptr, nullptr, out_result, {}, nullptr, &diag.phase);
}

static int package_copy_package(const openxml_view_t* view, const openxml_cmd_package_copy_package_t* req,
                                openxml_result_t** out_result, QueryDiagnostic& diag) {
    if (!out_result) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    const bool has_path = (req->present_bits[0] & (UINT64_C(1) << 0)) != 0;
    const Text path = has_path ? text(req->path) : Text{};
    const bool overwrite = (req->present_bits[0] & (UINT64_C(1) << 1)) != 0 &&
                           req->overwrite == OPENXML_TRIBOOL_YES;
    const bool output_memory = (req->present_bits[0] & (UINT64_C(1) << 2)) != 0 &&
                               req->output_memory == OPENXML_TRIBOOL_YES;
    ox::CopyPackageResult copied{};
    ox::PreparedCopy zip;
    if (auto e = status(doc.prepare_copy_package(path, has_path, output_memory, copied, zip))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_text(root, "sha256", Text(copied.sha256.data(), copied.sha256.size()));
    const uint32_t sha_node = tree.ok && tree.nodes.size() > 0 ? static_cast<uint32_t>(tree.nodes.size() - 1u) : UINT32_MAX;
    const uint32_t sha_off = (sha_node != UINT32_MAX) ? tree.nodes[sha_node].text_offset : 0u;
    tree.add_int(root, "byte_length", static_cast<int64_t>(copied.byte_length));
    tree.add_int(root, "part_count", static_cast<int64_t>(copied.part_count));
    if (has_path) {
        tree.add_text(root, "path", path);
        tree.add_bool(root, "written", true);
    }
    if (output_memory) {
        tree.add_text(root, "base64", copied.base64.text());
    }
    if (!tree.ok) return tree.error;
    char* sha_dst = nullptr;
    const int mat = acquire_initialized(env, Budget::blob_leases, out_result, [&](openxml_result_t& result) -> int {
        const int rc = tree.materialize(result, doc.revision);
        if (rc == OPENXML_OK && result.value && result.value->utf8_pool.ptr &&
            sha_off + copied.sha256.size() <= result.value->utf8_pool.byte_len) {
            sha_dst = const_cast<char*>(result.value->utf8_pool.ptr) + sha_off;
        }
        return rc;
    }, env);
    if (mat != OPENXML_OK) return mat;
    if (has_path) {
        diag.phase = OPENXML_ERROR_PHASE_EXECUTION;
        if (auto e = status(doc.publish_copy_file(path, overwrite, zip, copied.sha256))) {
            revoke(*out_result);
            *out_result = nullptr;
            return e;
        }
        if (zip.plan && sha_dst) {
            std::memcpy(sha_dst, copied.sha256.data(), copied.sha256.size());
        }
    }
    return OPENXML_OK;
}


extern "C" {
int32_t openxml_view_exec(const openxml_view_t* key, uint32_t op_id, const void* req,
                          openxml_result_t** out, openxml_error_t** out_err) {
    if ((out_err && !aligned(out_err)) || !aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    *out = nullptr;
    Pin pin(key);
    if (!pin) return OPENXML_ERR_STALE_LOCATOR;
    const auto* view = &*pin;
#ifdef OPENXML_HANDLE_PROBES
    if (probe::after_query_pin) probe::after_query_pin(probe::context);
#endif
    const bool style = op_id == OPENXML_OP_WORD_STYLES_INSPECT;
    if (int e = preflight(op_id, false, req, {}))
        return report(view->env, e, op_id, OPENXML_ERROR_PHASE_PREFLIGHT,
                      style ? "/view/word/style" : "/view/request", out_err);

    QueryDiagnostic err{};
    const int code = [&]() -> int {
        switch (op_id) {
#include "generated/queries.inc"
        default: return OPENXML_ERR_UNSUPPORTED_REQUIRED;
        }
    }();
    const auto path = err.phase == OPENXML_ERROR_PHASE_PUBLICATION ? "/view/result" :
                      style ? "/view/word/style" : "/view/query";
    return report(view->env, code, op_id, err.phase, path, out_err);
}
int32_t openxml_view_inspect_word_style(const openxml_view_t* key, const openxml_cmd_word_inspect_style_t* req,
                                        openxml_result_t** out, openxml_error_t** err) {
    return openxml_view_exec(key, OPENXML_OP_WORD_STYLES_INSPECT, req, out, err);
}
const openxml_resolved_run_style_t* openxml_result_as_word_style(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->style : nullptr;
    });
}
const openxml_result_view_t* openxml_result_as_value(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->value : nullptr;
    });
}
void openxml_result_release(openxml_result_t* result) { revoke(result); }
int32_t openxml_package_validate(openxml_env_t* key, const void* bytes, uint64_t byte_len) {
    if (!key || !bytes || byte_len > UINTPTR_MAX-reinterpret_cast<uintptr_t>(bytes)) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin env(key);
    if (!env) return OPENXML_ERR_STALE_LOCATOR;
    return status(env->validate({static_cast<const std::byte*>(bytes), static_cast<size_t>(byte_len)}));
}
int32_t openxml_doc_snapshot(const openxml_doc_t* key, char* dest, uint64_t capacity, uint64_t* required) {
    if (!key || !aligned(required) || capacity > UINTPTR_MAX-reinterpret_cast<uintptr_t>(dest))
        return OPENXML_ERR_INVALID_ARGUMENT;
    Pin doc(key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    std::lock_guard lock(doc->gate);
    if (!doc->writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
    return status(doc->snapshot(dest, static_cast<size_t>(capacity), *required));
}
} // extern "C"
