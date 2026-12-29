#ifndef OPENXML_SESSION_H
#define OPENXML_SESSION_H
#include <openxml/c/openxml_abi.h>
#include <string.h>

/* Live host session bridge helpers (pure C11, zero JSON).
 * Provides atomic Take/Attach ownership, three-way permission intersection,
 * dual-factor host fencing, and minimal patch publication helpers. */

#define OPENXML_SESSION_PERM_READ        (UINT32_C(1) << 0)
#define OPENXML_SESSION_PERM_WRITE       (UINT32_C(1) << 1)
#define OPENXML_SESSION_PERM_STAGE       (UINT32_C(1) << 2)
#define OPENXML_SESSION_PERM_RAW_XML     (UINT32_C(1) << 3)
#define OPENXML_SESSION_PERM_EXTERNAL_IO (UINT32_C(1) << 4)
#define OPENXML_SESSION_PERM_ALL         UINT32_C(0x1F)

static inline void openxml_session_options_init(openxml_session_options_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_session_options_set_host(
        openxml_session_options_t* opts, uint32_t host_kind, openxml_str_t host_revision_token) {
    if (!opts) return;
    opts->host_kind = host_kind;
    opts->present_bits[0] |= UINT64_C(1) << 4;
    if (host_revision_token.ptr && host_revision_token.byte_len) {
        opts->host_revision_token = host_revision_token;
        opts->present_bits[0] |= UINT64_C(1) << 0;
    }
}

static inline void openxml_session_options_set_perms(
        openxml_session_options_t* opts, uint32_t session_perms, uint32_t host_perms) {
    if (!opts) return;
    opts->session_perms = session_perms;
    opts->host_perms = host_perms;
    opts->present_bits[0] |= (UINT64_C(1) << 5) | (UINT64_C(1) << 6);
}

static inline void openxml_session_options_set_target_part(
        openxml_session_options_t* opts, openxml_str_t target_part_uri) {
    if (!opts) return;
    opts->target_part_uri = target_part_uri;
    opts->present_bits[0] |= UINT64_C(1) << 1;
}

static inline void openxml_session_options_set_event_callback(
        openxml_session_options_t* opts, openxml_live_event_fn callback, void* context) {
    if (!opts) return;
    opts->event_callback = callback;
    opts->event_context = context;
    opts->present_bits[0] |= (UINT64_C(1) << 2) | (UINT64_C(1) << 3);
}

static inline void openxml_host_fence_init(openxml_host_fence_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_host_fence_set_sha256(
        openxml_host_fence_t* fence, openxml_str_t canonical_range_sha256) {
    if (!fence) return;
    fence->canonical_range_sha256 = canonical_range_sha256;
}

static inline void openxml_host_fence_set_host_token(
        openxml_host_fence_t* fence, openxml_str_t host_revision_token) {
    if (!fence) return;
    fence->host_revision_token = host_revision_token;
    fence->present_bits[0] |= UINT64_C(1) << 0;
}

static inline void openxml_host_fence_set_expected_revision(
        openxml_host_fence_t* fence, uint64_t expected_revision) {
    if (!fence) return;
    fence->expected_revision = expected_revision;
    fence->present_bits[0] |= UINT64_C(1) << 1;
}

static inline void openxml_host_fence_set_host_perms(
        openxml_host_fence_t* fence, uint32_t host_perms) {
    if (!fence) return;
    fence->host_perms = host_perms;
    fence->present_bits[0] |= UINT64_C(1) << 2;
}

static inline void openxml_session_info_init(openxml_session_info_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_live_patch_info_init(openxml_live_patch_info_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline int openxml_session_has_perm(const openxml_session_info_t* info, uint32_t perm) {
    if (!info) return 0;
    if ((info->present_bits[0] & (UINT64_C(1) << 8)) == 0) return 0;
    return (info->effective_perms & perm) == perm;
}

#endif
