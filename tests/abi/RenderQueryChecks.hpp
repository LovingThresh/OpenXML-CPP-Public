#pragma once

#include <openxml/c/openxml_render_view.h>
#include <cstddef>
#include <cstring>

// Exercise the public projections with actual old storage as well as advertised
// short prefixes backed by a full struct. A truncated bit must fail before any
// domain-specific defaults or ranges are consulted.
template<class Query, class Project, size_t N>
bool check_render_prefix(openxml_view_t* view, Project project, Query valid,
                         const size_t (&field_ends)[N], size_t prefix) {
    auto check = [&](const Query* req, int expected) {
        openxml_result_t* result{};
        int code = project(view, req, &result, nullptr);
        bool correct = code == expected && (result != nullptr) == (expected == OPENXML_OK);
        if (result) openxml_result_release(result);
        return correct;
    };
    for (size_t bit = 0; bit < N; ++bit) {
        Query q{};
        q.hdr.struct_size = static_cast<uint32_t>(field_ends[bit] - 1);
        q.present_bits[0] = UINT64_C(1) << bit;
        if (!check(&q, OPENXML_ERR_ABI_STRUCT_MISMATCH)) return false;
    }
    Query q{};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] = UINT64_C(1) << N;
    if (!check(&q, OPENXML_ERR_UNSUPPORTED_REQUIRED)) return false;
    q.present_bits[0] = 0;
    q.hdr.abi_minor = OPENXML_ABI_MINOR + 1;
    if (!check(&q, OPENXML_ERR_ABI_STRUCT_MISMATCH)) return false;
    q.hdr.abi_minor = OPENXML_ABI_MINOR;
    q.hdr.flags = 1;
    if (!check(&q, OPENXML_ERR_ABI_STRUCT_MISMATCH)) return false;
    q.hdr.flags = 0;
    q.reserved_tail = 1;
    if (!check(&q, OPENXML_ERR_INVALID_ARGUMENT)) return false;
    if constexpr (requires { q.reserved_pad; }) {
        q.reserved_tail = 0;
        q.reserved_pad = 1;
        if (!check(&q, OPENXML_ERR_INVALID_ARGUMENT)) return false;
    }
    struct Extended { Query query; uint64_t future; } ext{valid, UINT64_MAX};
    ext.query.hdr.struct_size = sizeof(ext);
    if (!check(&ext.query, OPENXML_OK)) return false;
    valid.hdr.struct_size = static_cast<uint32_t>(prefix);
    std::memset(reinterpret_cast<unsigned char*>(&valid) + prefix, 0xff, sizeof(valid) - prefix);
    if (!check(&valid, OPENXML_OK)) return false;
    struct alignas(Query) HeaderOnly { openxml_hdr_t hdr; uint64_t bits; } old{};
    old.hdr.struct_size = sizeof(old);
    old.bits = 1;
    return check(reinterpret_cast<const Query*>(&old), OPENXML_ERR_ABI_STRUCT_MISMATCH);
}
