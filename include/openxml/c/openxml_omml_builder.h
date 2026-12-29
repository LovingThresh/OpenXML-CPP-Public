/**
 * @file openxml_omml_builder.h
 * @brief Zero-allocation C11 Arena Builder for flat-indexed OMML math trees.
 *
 * Caller supplies backing buffers for nodes, props and UTF-8 bytes. No heap
 * allocation occurs; every container begin must be balanced by a matching end
 * before calling openxml_omml_builder_finish().
 */
#ifndef OPENXML_OMML_BUILDER_H
#define OPENXML_OMML_BUILDER_H

#include <openxml/c/openxml_abi.h>
#include <stddef.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OPENXML_OMML_NONE UINT32_MAX
#define OPENXML_OMML_BUILDER_MAX_DEPTH 256u

typedef struct openxml_omml_builder_t {
    openxml_omml_node_t* nodes;
    uint32_t node_cap;
    uint32_t node_len;

    openxml_omml_props_t* props;
    uint32_t props_cap;
    uint32_t props_len;

    char* utf8;
    uint32_t utf8_cap;
    uint32_t utf8_len;

    uint32_t stack[OPENXML_OMML_BUILDER_MAX_DEPTH];
    uint32_t last_child[OPENXML_OMML_BUILDER_MAX_DEPTH];
    uint32_t depth;
    uint8_t display_mode;
    uint32_t max_depth_limit;
    int32_t error;
} openxml_omml_builder_t;

static inline int32_t openxml_omml_builder_push_node(
    openxml_omml_builder_t* b, uint16_t kind, uint16_t role,
    uint32_t text_offset, uint32_t text_len, uint32_t props_idx, uint32_t* out_idx) {
    if (b->error) return b->error;
    if (b->node_len >= b->node_cap) { b->error = OPENXML_ERR_INVALID_ARGUMENT; return b->error; }
    const uint32_t idx = b->node_len++;
    openxml_omml_node_t* n = &b->nodes[idx];
    memset(n, 0, sizeof(*n));
    n->kind = kind;
    n->role = role;
    n->parent_idx = b->depth ? b->stack[b->depth - 1u] : OPENXML_OMML_NONE;
    n->first_child_idx = OPENXML_OMML_NONE;
    n->next_sibling_idx = OPENXML_OMML_NONE;
    n->text_offset = text_offset;
    n->text_len = text_len;
    n->props_idx = props_idx;
    if (b->depth) {
        const uint32_t d = b->depth - 1u;
        const uint32_t prev = b->last_child[d];
        if (prev == OPENXML_OMML_NONE) {
            b->nodes[b->stack[d]].first_child_idx = idx;
        } else {
            b->nodes[prev].next_sibling_idx = idx;
        }
        b->last_child[d] = idx;
    }
    if (out_idx) *out_idx = idx;
    return OPENXML_OK;
}

static inline int32_t openxml_omml_builder_push_props(
    openxml_omml_builder_t* b, const openxml_omml_props_t* p, uint32_t* out_idx) {
    if (!p) { *out_idx = OPENXML_OMML_NONE; return OPENXML_OK; }
    if (b->error) return b->error;
    if (b->props_len >= b->props_cap) { b->error = OPENXML_ERR_INVALID_ARGUMENT; return b->error; }
    const uint32_t idx = b->props_len++;
    b->props[idx] = *p;
    b->props[idx].hdr.struct_size = (uint32_t)sizeof(openxml_omml_props_t);
    *out_idx = idx;
    return OPENXML_OK;
}

static inline int32_t openxml_omml_builder_begin(
    openxml_omml_builder_t* b, uint16_t kind, uint16_t role, const openxml_omml_props_t* props) {
    if (!b || b->error) return b ? b->error : OPENXML_ERR_INVALID_ARGUMENT;
    if (b->depth == 0 && kind != OPENXML_OMML_NODE_KIND_ROOT) {
        b->error = OPENXML_ERR_INVALID_ARGUMENT;
        return b->error;
    }
    if (b->depth >= OPENXML_OMML_BUILDER_MAX_DEPTH) {
        b->error = OPENXML_ERR_SECURITY_LIMIT;
        return b->error;
    }
    uint32_t pidx = OPENXML_OMML_NONE;
    if (openxml_omml_builder_push_props(b, props, &pidx) != OPENXML_OK) return b->error;
    uint32_t idx = 0;
    if (openxml_omml_builder_push_node(b, kind, role, 0u, 0u, pidx, &idx) != OPENXML_OK) return b->error;
    b->stack[b->depth] = idx;
    b->last_child[b->depth] = OPENXML_OMML_NONE;
    b->depth++;
    return OPENXML_OK;
}

static inline int32_t openxml_omml_builder_init(
    openxml_omml_builder_t* b,
    openxml_omml_node_t* nodes, uint32_t node_cap,
    openxml_omml_props_t* props, uint32_t props_cap,
    char* utf8, uint32_t utf8_cap,
    uint8_t display_mode) {
    if (!b || !nodes || node_cap == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    memset(b, 0, sizeof(*b));
    b->nodes = nodes;
    b->node_cap = node_cap;
    b->props = props;
    b->props_cap = props_cap;
    b->utf8 = utf8;
    b->utf8_cap = utf8_cap;
    b->display_mode = display_mode;
    b->max_depth_limit = 64u;
    return openxml_omml_builder_begin(b, OPENXML_OMML_NODE_KIND_ROOT, OPENXML_OMML_SLOT_ROLE_NONE, NULL);
}

static inline int32_t openxml_omml_builder_end(openxml_omml_builder_t* b) {
    if (!b || b->error) return b ? b->error : OPENXML_ERR_INVALID_ARGUMENT;
    if (b->depth <= 1u) { b->error = OPENXML_ERR_INVALID_ARGUMENT; return b->error; }
    b->depth--;
    return OPENXML_OK;
}

static inline int32_t openxml_omml_builder_run(
    openxml_omml_builder_t* b, uint16_t role, const char* text, uint32_t byte_len,
    const openxml_omml_props_t* props) {
    if (!b || b->error) return b ? b->error : OPENXML_ERR_INVALID_ARGUMENT;
    if (b->depth == 0 || (!text && byte_len != 0)) { b->error = OPENXML_ERR_INVALID_ARGUMENT; return b->error; }
    if (byte_len > b->utf8_cap - b->utf8_len || (byte_len && !b->utf8)) {
        b->error = OPENXML_ERR_INVALID_ARGUMENT;
        return b->error;
    }
    const uint32_t offset = b->utf8_len;
    if (byte_len) {
        memcpy(b->utf8 + offset, text, byte_len);
        b->utf8_len += byte_len;
    }
    uint32_t pidx = OPENXML_OMML_NONE;
    if (openxml_omml_builder_push_props(b, props, &pidx) != OPENXML_OK) return b->error;
    return openxml_omml_builder_push_node(b, OPENXML_OMML_NODE_KIND_RUN, role, offset, byte_len, pidx, NULL);
}

static inline int32_t openxml_omml_builder_run_cstr(
    openxml_omml_builder_t* b, uint16_t role, const char* cstr) {
    return openxml_omml_builder_run(b, role, cstr, cstr ? (uint32_t)strlen(cstr) : 0u, NULL);
}

static inline int32_t openxml_omml_builder_begin_frac(
    openxml_omml_builder_t* b, uint16_t role, uint8_t frac_type) {
    openxml_omml_props_t p;
    memset(&p, 0, sizeof(p));
    p.present_bits[0] = UINT64_C(1) << 4;
    p.frac_type = frac_type;
    return openxml_omml_builder_begin(b, OPENXML_OMML_NODE_KIND_FRAC, role, &p);
}

static inline int32_t openxml_omml_builder_begin_rad(
    openxml_omml_builder_t* b, uint16_t role, uint8_t hide_deg) {
    openxml_omml_props_t p;
    memset(&p, 0, sizeof(p));
    p.present_bits[0] = UINT64_C(1) << 6;
    p.rad_hide_deg = hide_deg ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
    return openxml_omml_builder_begin(b, OPENXML_OMML_NODE_KIND_RAD, role, &p);
}

static inline int32_t openxml_omml_builder_begin_sup(openxml_omml_builder_t* b, uint16_t role) {
    return openxml_omml_builder_begin(b, OPENXML_OMML_NODE_KIND_SUP, role, NULL);
}

static inline int32_t openxml_omml_builder_begin_sub(openxml_omml_builder_t* b, uint16_t role) {
    return openxml_omml_builder_begin(b, OPENXML_OMML_NODE_KIND_SUB, role, NULL);
}

static inline int32_t openxml_omml_builder_begin_sub_sup(openxml_omml_builder_t* b, uint16_t role) {
    return openxml_omml_builder_begin(b, OPENXML_OMML_NODE_KIND_SUB_SUP, role, NULL);
}

static inline int32_t openxml_omml_builder_begin_matrix(
    openxml_omml_builder_t* b, uint16_t role, uint16_t rows, uint16_t cols) {
    openxml_omml_props_t p;
    memset(&p, 0, sizeof(p));
    p.present_bits[0] = (UINT64_C(1) << 2) | (UINT64_C(1) << 3);
    p.matrix_rows = rows;
    p.matrix_cols = cols;
    return openxml_omml_builder_begin(b, OPENXML_OMML_NODE_KIND_MATRIX, role, &p);
}

static inline int32_t openxml_omml_builder_begin_delimiter(
    openxml_omml_builder_t* b, uint16_t role, uint32_t begin_cp, uint32_t end_cp, uint8_t grow) {
    openxml_omml_props_t p;
    memset(&p, 0, sizeof(p));
    p.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 5);
    p.begin_char_utf32 = begin_cp;
    p.end_char_utf32 = end_cp;
    p.delim_grow = grow ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
    return openxml_omml_builder_begin(b, OPENXML_OMML_NODE_KIND_DELIMITER, role, &p);
}

static inline int32_t openxml_omml_builder_begin_nary(
    openxml_omml_builder_t* b, uint16_t role, uint32_t op_cp, uint8_t grow) {
    openxml_omml_props_t p;
    memset(&p, 0, sizeof(p));
    p.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 5);
    p.begin_char_utf32 = op_cp;
    p.delim_grow = grow ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
    return openxml_omml_builder_begin(b, OPENXML_OMML_NODE_KIND_NARY, role, &p);
}

static inline int32_t openxml_omml_builder_begin_lim_low(openxml_omml_builder_t* b, uint16_t role) {
    return openxml_omml_builder_begin(b, OPENXML_OMML_NODE_KIND_LIM_LOW, role, NULL);
}

static inline int32_t openxml_omml_builder_begin_lim_upp(openxml_omml_builder_t* b, uint16_t role) {
    return openxml_omml_builder_begin(b, OPENXML_OMML_NODE_KIND_LIM_UPP, role, NULL);
}

static inline int32_t openxml_omml_builder_begin_group(openxml_omml_builder_t* b, uint16_t role) {
    return openxml_omml_builder_begin(b, OPENXML_OMML_NODE_KIND_GROUP, role, NULL);
}

static inline int32_t openxml_omml_builder_finish(
    const openxml_omml_builder_t* b, openxml_omml_tree_t* out_tree) {
    if (!b || !out_tree) return OPENXML_ERR_INVALID_ARGUMENT;
    if (b->error) return b->error;
    if (b->depth != 1u) return OPENXML_ERR_INVALID_ARGUMENT;
    memset(out_tree, 0, sizeof(*out_tree));
    out_tree->hdr.struct_size = (uint32_t)sizeof(*out_tree);
    out_tree->present_bits[0] = (UINT64_C(1) << 1) | (UINT64_C(1) << 2);
    out_tree->nodes.ptr = b->nodes;
    out_tree->nodes.len = b->node_len;
    out_tree->nodes.elem_stride = (uint32_t)sizeof(openxml_omml_node_t);
    out_tree->utf8_pool.ptr = b->utf8_len ? b->utf8 : "";
    out_tree->utf8_pool.byte_len = b->utf8_len;
    if (b->props_len > 0) {
        out_tree->present_bits[0] |= UINT64_C(1) << 0;
        out_tree->props_pool.ptr = b->props;
        out_tree->props_pool.len = b->props_len;
        out_tree->props_pool.elem_stride = (uint32_t)sizeof(openxml_omml_props_t);
    }
    out_tree->max_depth_limit = b->max_depth_limit;
    out_tree->display_mode = b->display_mode;
    return OPENXML_OK;
}

#ifdef __cplusplus
}
#endif

#endif /* OPENXML_OMML_BUILDER_H */
