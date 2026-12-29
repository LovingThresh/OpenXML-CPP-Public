/* Pure C11 standalone compile and runtime test for live host session helpers. */
#include <openxml/c/openxml_session.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "LiveSessionC:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

static openxml_str_t make_str(const char* s) {
    openxml_str_t out = {0};
    out.ptr = s;
    out.byte_len = (uint32_t)strlen(s);
    return out;
}

static const char* kFlatFragment =
    "<pkg:package xmlns:pkg=\"http://schemas.microsoft.com/office/2006/xmlPackage\">"
    "<pkg:part pkg:name=\"/_rels/.rels\" pkg:contentType=\"application/vnd.openxmlformats-package.relationships+xml\">"
    "<pkg:xmlData><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
    "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
    "</Relationships></pkg:xmlData></pkg:part>"
    "<pkg:part pkg:name=\"/word/document.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\">"
    "<pkg:xmlData><w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
    "<w:body><w:p><w:r><w:t>Hello C11 Live</w:t></w:r></w:p></w:body></w:document></pkg:xmlData></pkg:part>"
    "</pkg:package>";

typedef struct CallbackState {
    uint32_t event_count;
    uint32_t last_event;
    int32_t reentrant_ok;
} CallbackState;

static void on_event(void* ctx, openxml_session_t* session, uint32_t event_kind, uint64_t revision) {
    CallbackState* state = (CallbackState*)ctx;
    openxml_session_info_t info;
    (void)revision;
    state->event_count++;
    state->last_event = event_kind;
    openxml_session_info_init(&info);
    if (openxml_session_info(session, &info) == OPENXML_OK) {
        state->reentrant_ok = 1;
    }
}

static int32_t on_apply(void* ctx, openxml_session_t* session, uint32_t patch_kind,
                        const void* payload, uint64_t payload_bytes) {
    CallbackState* state = (CallbackState*)ctx;
    openxml_session_info_t info;
    (void)patch_kind;
    (void)payload;
    (void)payload_bytes;
    openxml_session_info_init(&info);
    if (openxml_session_info(session, &info) != OPENXML_OK) return OPENXML_ERR_TX_CONFLICT;
    state->reentrant_ok = 1;
    return OPENXML_OK;
}

static int check_zero_budgets(const openxml_env_t* env) {
    uint32_t i;
    for (i = 0; i < 7u; ++i) {
        uint64_t used = 1, limit = 0;
        CHECK(openxml_env_budget(env, i, &used, &limit) == OPENXML_OK);
        CHECK(used == 0);
    }
    return 0;
}

int main(void) {
    openxml_env_t* env = NULL;
    openxml_doc_t* doc = NULL;
    openxml_session_t* session = NULL;
    openxml_session_options_t opts;
    openxml_session_info_t info;
    openxml_host_fence_t fence;
    openxml_live_patch_info_t patch_info;
    openxml_blob_lease_t* payload = NULL;
    openxml_result_t* intent = NULL;
    openxml_view_t* view = NULL;
    CallbackState cb = {0, 0, 0};
    char sha[65];

    CHECK(openxml_env_create(NULL, &env) == OPENXML_OK);
    CHECK(openxml_doc_open_flat(env, kFlatFragment, (uint64_t)strlen(kFlatFragment),
                                OPENXML_SESSION_FRAGMENT, NULL, &doc) == OPENXML_OK);

    openxml_session_options_init(&opts);
    openxml_session_options_set_host(&opts, OPENXML_LIVE_HOST_KIND_OFFICE_JS, make_str("tok-c11-v1"));
    openxml_session_options_set_perms(&opts, OPENXML_SESSION_PERM_ALL, OPENXML_SESSION_PERM_ALL);
    openxml_session_options_set_event_callback(&opts, on_event, &cb);

    /* Reject malformed option structs before modifying document state. */
    opts.reserved = 1;
    CHECK(openxml_session_take(doc, &opts, &session) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    CHECK(!session);
    opts.reserved = 0;
    opts.hdr.struct_size = 8;
    CHECK(openxml_session_take(doc, &opts, &session) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    opts.hdr.struct_size = (uint32_t)sizeof(opts);
    opts.present_bits[0] |= UINT64_C(1) << 63;
    CHECK(openxml_session_take(doc, &opts, &session) == OPENXML_ERR_UNSUPPORTED_REQUIRED);
    opts.present_bits[0] &= ~(UINT64_C(1) << 63);

    CHECK(openxml_session_take(doc, &opts, &session) == OPENXML_OK);
    CHECK(session != NULL);
    CHECK(cb.event_count == 1u && cb.last_event == OPENXML_LIVE_EVENT_KIND_ATTACHED && cb.reentrant_ok == 1);

    /* Old document handle must reject further commands and release safely. */
    {
        openxml_borrow_t br = {0};
        CHECK(openxml_doc_borrow(doc, &br) == OPENXML_ERR_STALE_LOCATOR);
        openxml_doc_release(doc);
    }

    openxml_session_info_init(&info);
    CHECK(openxml_session_info(session, &info) == OPENXML_OK);
    CHECK(info.attach_mode == OPENXML_SESSION_ATTACH_MODE_TAKE);
    CHECK(info.host_kind == OPENXML_LIVE_HOST_KIND_OFFICE_JS);
    CHECK(info.doc_session == OPENXML_SESSION_FRAGMENT);
    CHECK(openxml_session_has_perm(&info, OPENXML_SESSION_PERM_READ));
    CHECK(openxml_session_has_perm(&info, OPENXML_SESSION_PERM_WRITE));
    CHECK(openxml_session_has_perm(&info, OPENXML_SESSION_PERM_STAGE));
    CHECK(info.detached == 0u && info.has_host_token == 1u);

    CHECK(openxml_session_canonical_sha256(session, sha, sizeof(sha)) == OPENXML_OK);
    CHECK(strlen(sha) == 64u);

    openxml_host_fence_init(&fence);
    openxml_host_fence_set_sha256(&fence, make_str(sha));
    openxml_host_fence_set_host_token(&fence, make_str("tok-c11-v1"));
    openxml_host_fence_set_expected_revision(&fence, 0u);
    openxml_host_fence_set_host_perms(&fence, OPENXML_SESSION_PERM_READ | OPENXML_SESSION_PERM_WRITE | OPENXML_SESSION_PERM_STAGE);
    CHECK(openxml_session_check_fence(session, &fence) == OPENXML_OK);
    CHECK(openxml_session_sync_fence(session, &fence) == OPENXML_OK);

    CHECK(openxml_session_view_acquire(session, &view) == OPENXML_OK);
    CHECK(view != NULL);
    openxml_view_release(view);

    openxml_live_patch_info_init(&patch_info);
    CHECK(openxml_session_publish_patch(session, &fence, on_apply, &cb,
                                        &patch_info, &payload, &intent, NULL, NULL) == OPENXML_OK);
    CHECK(patch_info.patch_kind == OPENXML_LIVE_PATCH_KIND_NONE);
    CHECK(patch_info.fence_verified == 1u);
    CHECK(payload == NULL && intent != NULL);
    openxml_result_release(intent);

    CHECK(openxml_session_restrict_perms(session, OPENXML_SESSION_PERM_READ) == OPENXML_OK);
    openxml_session_info_init(&info);
    CHECK(openxml_session_info(session, &info) == OPENXML_OK);
    CHECK(openxml_session_has_perm(&info, OPENXML_SESSION_PERM_READ));
    CHECK(!openxml_session_has_perm(&info, OPENXML_SESSION_PERM_WRITE));

    CHECK(openxml_session_detach(session) == OPENXML_OK);
    CHECK(openxml_session_detach(session) == OPENXML_ERR_DOC_DETACHED);
    openxml_session_release(session);

    CHECK(!check_zero_budgets(env));
    CHECK(openxml_env_destroy(env) == OPENXML_OK);
    return 0;
}
