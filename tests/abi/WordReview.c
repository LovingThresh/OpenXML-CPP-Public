/* Pure C11 consumer exercising comments, threaded replies, revisions,
 * document protection and Office 2021 document tasks without a codec. */
#include <openxml/c/openxml_abi.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "review:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define INIT(req, bits) do { (req).hdr.struct_size = sizeof(req); (req).present_bits[0] = (bits); } while (0)

static openxml_str_t str(const char* text) {
    openxml_str_t s = {0};
    s.ptr = text;
    s.byte_len = (uint32_t)strlen(text);
    return s;
}

static int apply_word_review(openxml_doc_t* doc, openxml_tx_t* tx, int force_fail) {
    openxml_edit_receipt_t receipt = {0};
    openxml_cmd_word_add_comment_t add = {0};
    openxml_cmd_word_manage_comments_t mc = {0};
    openxml_cmd_word_add_document_task_t add_task = {0};
    openxml_cmd_word_update_document_task_t upd_task = {0};
    openxml_cmd_word_set_track_revisions_t track = {0};
    openxml_cmd_word_manage_revisions_t rev = {0};
    openxml_cmd_word_protect_document_t prot = {0};

    INIT(add, 1u | 4u | 8u | 16u | 32u | 64u);
    add.block_id = str("p:0");
    add.quote = str("Contract");
    add.text = str("Verify governing law.");
    add.author = str("Alice");
    add.initials = str("AL");
    add.timestamp_utc = str("2026-12-24T10:00:00Z");
    add.start_offset = 0;
    add.end_offset = 8;
    if (force_fail) {
        add.quote = str("Wrong");
        CHECK(openxml_word_review_add_comment(doc, tx, &add, &receipt, NULL) == OPENXML_ERR_STALE_LOCATOR);
        add.quote = str("Contract");
        CHECK(openxml_word_review_add_comment(doc, tx, &add, &receipt, NULL) == OPENXML_ERR_STALE_LOCATOR);
        return 0;
    }
    CHECK(!openxml_word_review_add_comment(doc, tx, &add, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 1));

    INIT(mc, 1u | 2u | 4u | 8u | 16u | 32u);
    mc.action = OPENXML_WORD_ACTION_MANAGE_COMMENTS_REPLY;
    mc.comment_id = str("0");
    mc.text = str("Confirmed Delaware law.");
    mc.author = str("Bob");
    mc.initials = str("BO");
    mc.timestamp_utc = str("2026-12-24T10:05:00Z");
    CHECK(!openxml_word_review_manage_comments(doc, tx, &mc, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 2));

    memset(&mc, 0, sizeof(mc));
    INIT(mc, 1u | 32u | 64u);
    mc.action = OPENXML_WORD_ACTION_MANAGE_COMMENTS_SET_DONE;
    mc.comment_id = str("0");
    mc.done = OPENXML_TRIBOOL_YES;
    CHECK(!openxml_word_review_manage_comments(doc, tx, &mc, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 3));

    memset(&mc, 0, sizeof(mc));
    INIT(mc, 1u | 2u | 32u);
    mc.action = OPENXML_WORD_ACTION_MANAGE_COMMENTS_EDIT;
    mc.comment_id = str("0");
    mc.text = str("Verify Delaware law.");
    CHECK(!openxml_word_review_manage_comments(doc, tx, &mc, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 4));

    memset(&mc, 0, sizeof(mc));
    INIT(mc, 32u);
    mc.action = OPENXML_WORD_ACTION_MANAGE_COMMENTS_LIST;
    CHECK(!openxml_word_review_manage_comments(doc, tx, &mc, &receipt, NULL));
    CHECK(receipt.changed == 2 && (tx || receipt.revision == 4));

    INIT(add_task, 1u);
    add_task.comment_id = str("0");
    add_task.assignee = str("Bob");
    add_task.due_utc = str("2026-12-31T17:00:00Z");
    CHECK(!openxml_word_review_add_document_task(doc, tx, &add_task, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 5));

    INIT(upd_task, 1u);
    upd_task.task_id = str("{12345678-1234-5678-9ABC-000000000001}");
    upd_task.assignee = str("Carol");
    upd_task.done = OPENXML_TRIBOOL_YES;
    CHECK(!openxml_word_review_update_document_task(doc, tx, &upd_task, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 6));

    INIT(track, 0);
    track.enabled = OPENXML_TRIBOOL_YES;
    CHECK(!openxml_word_review_set_track_revisions(doc, tx, &track, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 7));
    CHECK(!openxml_word_review_set_track_revisions(doc, tx, &track, &receipt, NULL));
    CHECK(receipt.changed == 0 && (tx || receipt.revision == 7));

    INIT(rev, 1u | 4u);
    rev.action = OPENXML_WORD_ACTION_MANAGE_REVISIONS_ACCEPT_ONE;
    rev.revision_id = str("10");
    CHECK(!openxml_word_review_manage_revisions(doc, tx, &rev, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 8));

    INIT(rev, 1u | 4u);
    rev.action = OPENXML_WORD_ACTION_MANAGE_REVISIONS_REJECT_ONE;
    rev.revision_id = str("11");
    CHECK(!openxml_word_review_manage_revisions(doc, tx, &rev, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 9));

    INIT(prot, 1u | 2u | 4u);
    prot.kind = str("forms");
    prot.enforce = OPENXML_TRIBOOL_YES;
    prot.allow_formatting = OPENXML_TRIBOOL_YES;
    CHECK(!openxml_word_review_protect_document(doc, tx, &prot, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 10));
    return 0;
}

static const char source[] =
    "<p:package xmlns:p=\"http://schemas.microsoft.com/office/2006/xmlPackage\">"
    "<p:part p:name=\"/word/document.xml\" "
    "p:contentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\">"
    "<p:xmlData><x:document xmlns:x=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
    "<x:body><x:p><x:r><x:t>Contract clause </x:t></x:r>"
    "<x:ins x:id=\"10\" x:author=\"Alice\"><x:r><x:t>alpha</x:t></x:r></x:ins>"
    "<x:del x:id=\"11\" x:author=\"Bob\"><x:r><x:delText xml:space=\"preserve\"> beta</x:delText></x:r></x:del>"
    "</x:p><x:sectPr/></x:body></x:document></p:xmlData></p:part></p:package>";

static int contains(const void* data, uint64_t size, const char* expected) {
    const size_t len = strlen(expected);
    for (uint64_t i = 0; i + len <= size; ++i)
        if (!memcmp((const char*)data + i, expected, len)) return 1;
    return 0;
}

#ifdef TEST_PROTOCOL
int compare_word_review(openxml_env_t* env, const char* source, const void* data, uint64_t size);
#endif

int main(void) {
    openxml_env_t* env = NULL;
    openxml_doc_t* doc = NULL;
    openxml_tx_t* tx = NULL;
    openxml_blob_lease_t *before = NULL, *restored = NULL, *after = NULL;
    const void *original = NULL, *actual = NULL;
    uint64_t length = 0, size = 0;
    CHECK(!openxml_env_create(NULL, &env));
    CHECK(!openxml_doc_open_flat(env, source, sizeof(source) - 1, 0, NULL, &doc));
    CHECK(!openxml_doc_save_flat(doc, &before, NULL));
    CHECK(!openxml_blob_data(before, &original, &length));
    for (int retry = 0; retry < 2; ++retry) {
        CHECK(!openxml_tx_begin(doc, NULL, &tx));
        CHECK(!apply_word_review(doc, tx, !retry));
        openxml_tx_release(tx);
        CHECK(!openxml_doc_save_flat(doc, &restored, NULL));
        CHECK(!openxml_blob_data(restored, &actual, &size));
        CHECK(size == length && !memcmp(original, actual, (size_t)size));
        openxml_blob_release(restored);
    }
    openxml_blob_release(before);
    CHECK(!apply_word_review(doc, NULL, 0));
    CHECK(!openxml_doc_save_flat(doc, &after, NULL));
    CHECK(!openxml_blob_data(after, &actual, &size));
    CHECK(contains(actual, size, "Verify Delaware law."));
    CHECK(contains(actual, size, "Confirmed Delaware law."));
    CHECK(contains(actual, size, "w15:paraIdParent="));
    CHECK(contains(actual, size, "w15:done=\"1\""));
    CHECK(contains(actual, size, "w16cid:commentsIds"));
    CHECK(contains(actual, size, "w16cex:commentsExtensible"));
    CHECK(contains(actual, size, "tasks.xml"));
    CHECK(contains(actual, size, "percentComplete=\"100\""));
    CHECK(contains(actual, size, "dueDate=\"2026-12-31T17:00:00Z\""));
    CHECK(contains(actual, size, "trackRevisions"));
    CHECK(contains(actual, size, "w:edit=\"forms\""));
    CHECK(contains(actual, size, "alpha"));
    CHECK(contains(actual, size, " beta"));
    CHECK(!contains(actual, size, "delText"));
#ifdef TEST_PROTOCOL
    CHECK(!compare_word_review(env, source, actual, size));
#endif
    openxml_blob_release(after);
    openxml_doc_release(doc);
    CHECK(!openxml_env_destroy(env));
    return 0;
}
