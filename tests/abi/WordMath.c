/* Pure C11 consumer exercising flat-indexed OMML Arena Builder, insert, inspect,
 * transaction rollback/retry and O(N) malicious node-pool rejection without a codec. */
#include <openxml/c/openxml_omml_builder.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "math:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

static openxml_str_t str(const char* text) {
    openxml_str_t s = {0};
    s.ptr = text;
    s.byte_len = (uint32_t)strlen(text);
    return s;
}

static int build_quadratic(openxml_omml_builder_t* b,
                           openxml_omml_node_t* nodes, uint32_t ncap,
                           openxml_omml_props_t* props, uint32_t pcap,
                           char* utf8, uint32_t ucap,
                           openxml_omml_tree_t* out_tree) {
    CHECK(!openxml_omml_builder_init(b, nodes, ncap, props, pcap, utf8, ucap, OPENXML_OMML_DISPLAY_MODE_DISPLAY));
    CHECK(!openxml_omml_builder_run_cstr(b, OPENXML_OMML_SLOT_ROLE_BODY, "x="));
    CHECK(!openxml_omml_builder_begin_frac(b, OPENXML_OMML_SLOT_ROLE_BODY, OPENXML_OMML_FRAC_TYPE_BAR));
    CHECK(!openxml_omml_builder_run_cstr(b, OPENXML_OMML_SLOT_ROLE_NUM, "-b\xC2\xB1"));
    CHECK(!openxml_omml_builder_begin_rad(b, OPENXML_OMML_SLOT_ROLE_NUM, 1));
    CHECK(!openxml_omml_builder_begin_sup(b, OPENXML_OMML_SLOT_ROLE_RAD_E));
    CHECK(!openxml_omml_builder_run_cstr(b, OPENXML_OMML_SLOT_ROLE_BASE, "b"));
    CHECK(!openxml_omml_builder_run_cstr(b, OPENXML_OMML_SLOT_ROLE_SUP, "2"));
    CHECK(!openxml_omml_builder_end(b));
    CHECK(!openxml_omml_builder_run_cstr(b, OPENXML_OMML_SLOT_ROLE_RAD_E, "-4ac"));
    CHECK(!openxml_omml_builder_end(b));
    CHECK(!openxml_omml_builder_run_cstr(b, OPENXML_OMML_SLOT_ROLE_DEN, "2a"));
    CHECK(!openxml_omml_builder_end(b));
    CHECK(!openxml_omml_builder_finish(b, out_tree));
    CHECK(out_tree->nodes.len == 10 && out_tree->utf8_pool.byte_len == 14);
    CHECK(nodes[9].text_offset == 12 && nodes[9].text_len == 2);
    return 0;
}

static int apply_all_equations(openxml_doc_t* doc, openxml_tx_t* tx, int force_fail) {
    openxml_omml_node_t nodes[32];
    openxml_omml_props_t props[8];
    char utf8[256];
    openxml_omml_builder_t b;
    openxml_omml_tree_t tree;
    openxml_edit_receipt_t receipt = {0};
    openxml_cmd_word_insert_omml_t req = {0};

    CHECK(!build_quadratic(&b, nodes, 32, props, 8, utf8, 256, &tree));
    req.hdr.struct_size = sizeof(req);
    req.anchor_locator = str("p:0");
    req.tree = &tree;
    req.insert_position = OPENXML_INSERT_POS_AFTER;
    CHECK(!openxml_word_math_insert_omml(doc, tx, &req, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 1));

    /* 2x2 bracketed matrix */
    CHECK(!openxml_omml_builder_init(&b, nodes, 32, props, 8, utf8, 256, OPENXML_OMML_DISPLAY_MODE_DISPLAY));
    CHECK(!openxml_omml_builder_begin_delimiter(&b, OPENXML_OMML_SLOT_ROLE_BODY, '[', ']', 1));
    CHECK(!openxml_omml_builder_begin_matrix(&b, OPENXML_OMML_SLOT_ROLE_BODY, 2, 2));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_BODY, "a"));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_BODY, "b"));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_BODY, "c"));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_BODY, "d"));
    CHECK(!openxml_omml_builder_end(&b));
    CHECK(!openxml_omml_builder_end(&b));
    CHECK(!openxml_omml_builder_finish(&b, &tree));
    CHECK(!openxml_word_math_insert_omml(doc, tx, &req, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 2));

    /* Definite integral */
    CHECK(!openxml_omml_builder_init(&b, nodes, 32, props, 8, utf8, 256, OPENXML_OMML_DISPLAY_MODE_DISPLAY));
    CHECK(!openxml_omml_builder_begin_nary(&b, OPENXML_OMML_SLOT_ROLE_BODY, 0x222Bu, 1));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_SUB, "0"));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_SUP, "1"));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_BODY, "x^2 dx"));
    CHECK(!openxml_omml_builder_end(&b));
    CHECK(!openxml_omml_builder_finish(&b, &tree));
    CHECK(!openxml_word_math_insert_omml(doc, tx, &req, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 3));

    /* Lower limit */
    CHECK(!openxml_omml_builder_init(&b, nodes, 32, props, 8, utf8, 256, OPENXML_OMML_DISPLAY_MODE_INLINE));
    CHECK(!openxml_omml_builder_begin_lim_low(&b, OPENXML_OMML_SLOT_ROLE_BODY));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_BASE, "lim"));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_LIM, "x\xE2\x86\x92""a"));
    CHECK(!openxml_omml_builder_end(&b));
    CHECK(!openxml_omml_builder_finish(&b, &tree));
    if (force_fail) {
        /* Force self-cycle rejection inside transaction */
        nodes[1].first_child_idx = 1;
        CHECK(openxml_word_math_insert_omml(doc, tx, &req, &receipt, NULL) == OPENXML_ERR_INVALID_ARGUMENT);
        return 0;
    }
    CHECK(!openxml_word_math_insert_omml(doc, tx, &req, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 4));
    return 0;
}

static int check_malicious_pools(openxml_doc_t* doc) {
    openxml_omml_node_t nodes[8];
    openxml_omml_props_t props[2];
    char utf8[32];
    openxml_omml_builder_t b;
    openxml_omml_tree_t tree;
    openxml_edit_receipt_t receipt = {0};
    openxml_cmd_word_insert_omml_t req = {0};
    req.hdr.struct_size = sizeof(req);
    req.anchor_locator = str("p:0");
    req.tree = &tree;
    req.insert_position = OPENXML_INSERT_POS_AFTER;

    CHECK(!openxml_omml_builder_init(&b, nodes, 8, props, 2, utf8, 32, OPENXML_OMML_DISPLAY_MODE_INLINE));
    CHECK(!openxml_omml_builder_begin_frac(&b, OPENXML_OMML_SLOT_ROLE_BODY, OPENXML_OMML_FRAC_TYPE_BAR));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_NUM, "a"));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_DEN, "b"));
    CHECK(!openxml_omml_builder_end(&b));
    CHECK(!openxml_omml_builder_finish(&b, &tree));

    /* 1. Self-cycle via parent_idx */
    nodes[1].parent_idx = 1;
    CHECK(openxml_word_math_insert_omml(doc, NULL, &req, &receipt, NULL) == OPENXML_ERR_INVALID_ARGUMENT);
    nodes[1].parent_idx = 0;

    /* 2. Backward sibling cycle */
    nodes[3].next_sibling_idx = 2;
    CHECK(openxml_word_math_insert_omml(doc, NULL, &req, &receipt, NULL) == OPENXML_ERR_INVALID_ARGUMENT);
    nodes[3].next_sibling_idx = OPENXML_OMML_NONE;

    /* 3. Depth exceeding max_depth_limit */
    tree.max_depth_limit = 2;
    CHECK(openxml_word_math_insert_omml(doc, NULL, &req, &receipt, NULL) == OPENXML_ERR_INVALID_ARGUMENT);
    tree.max_depth_limit = 64;

    /* 4. Wrong slot role ordering (DEN before NUM) */
    nodes[2].role = OPENXML_OMML_SLOT_ROLE_DEN;
    nodes[3].role = OPENXML_OMML_SLOT_ROLE_NUM;
    CHECK(openxml_word_math_insert_omml(doc, NULL, &req, &receipt, NULL) == OPENXML_ERR_INVALID_ARGUMENT);
    nodes[2].role = OPENXML_OMML_SLOT_ROLE_NUM;
    nodes[3].role = OPENXML_OMML_SLOT_ROLE_DEN;

    /* 5. Invalid UTF-8 in pool */
    utf8[0] = (char)0xFF;
    CHECK(openxml_word_math_insert_omml(doc, NULL, &req, &receipt, NULL) == OPENXML_ERR_INVALID_UTF8_OR_XML);
    utf8[0] = 'a';

    /* 6. Invalid UTF-32 surrogate in delimiter */
    CHECK(!openxml_omml_builder_init(&b, nodes, 8, props, 2, utf8, 32, OPENXML_OMML_DISPLAY_MODE_INLINE));
    CHECK(!openxml_omml_builder_begin_delimiter(&b, OPENXML_OMML_SLOT_ROLE_BODY, 0xD800u, ']', 1));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_BODY, "x"));
    CHECK(!openxml_omml_builder_end(&b));
    CHECK(!openxml_omml_builder_finish(&b, &tree));
    CHECK(openxml_word_math_insert_omml(doc, NULL, &req, &receipt, NULL) == OPENXML_ERR_INVALID_ARGUMENT);

    /* 7. Matrix dimension mismatch (2x2 expects 4 children, given 2) */
    CHECK(!openxml_omml_builder_init(&b, nodes, 8, props, 2, utf8, 32, OPENXML_OMML_DISPLAY_MODE_DISPLAY));
    CHECK(!openxml_omml_builder_begin_matrix(&b, OPENXML_OMML_SLOT_ROLE_BODY, 2, 2));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_BODY, "a"));
    CHECK(!openxml_omml_builder_run_cstr(&b, OPENXML_OMML_SLOT_ROLE_BODY, "b"));
    CHECK(!openxml_omml_builder_end(&b));
    CHECK(!openxml_omml_builder_finish(&b, &tree));
    CHECK(openxml_word_math_insert_omml(doc, NULL, &req, &receipt, NULL) == OPENXML_ERR_INVALID_ARGUMENT);

    /* Revision must remain 0 after every rejection. */
    uint32_t state = 0;
    uint64_t rev = 99;
    CHECK(!openxml_doc_state(doc, &state, &rev) && rev == 0);
    return 0;
}

static const char source[] =
    "<p:package xmlns:p=\"http://schemas.microsoft.com/office/2006/xmlPackage\">"
    "<p:part p:name=\"/word/document.xml\" "
    "p:contentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\">"
    "<p:xmlData><x:document xmlns:x=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
    "<x:body><x:p><x:r><x:t>Equation host paragraph.</x:t></x:r></x:p><x:sectPr/></x:body>"
    "</x:document></p:xmlData></p:part></p:package>";

static int contains(const void* data, uint64_t size, const char* expected) {
    const size_t len = strlen(expected);
    for (uint64_t i = 0; i + len <= size; ++i)
        if (!memcmp((const char*)data + i, expected, len)) return 1;
    return 0;
}

#ifdef TEST_PROTOCOL
int compare_word_math(openxml_env_t* env, const char* source, const void* data, uint64_t size);
#endif

int main(void) {
    openxml_env_t* env = NULL;
    openxml_doc_t* doc = NULL;
    openxml_tx_t* tx = NULL;
    openxml_view_t* view = NULL;
    openxml_result_t* result = NULL;
    openxml_blob_lease_t *before = NULL, *restored = NULL, *after = NULL;
    const void *original = NULL, *actual = NULL;
    uint64_t length = 0, size = 0;

    CHECK(!openxml_env_create(NULL, &env));
    CHECK(!openxml_doc_open_flat(env, source, sizeof(source) - 1, 0, NULL, &doc));
    CHECK(!check_malicious_pools(doc));

    CHECK(!openxml_doc_save_flat(doc, &before, NULL));
    CHECK(!openxml_blob_data(before, &original, &length));
    for (int retry = 0; retry < 2; ++retry) {
        CHECK(!openxml_tx_begin(doc, NULL, &tx));
        CHECK(!apply_all_equations(doc, tx, !retry));
        openxml_tx_release(tx);
        CHECK(!openxml_doc_save_flat(doc, &restored, NULL));
        CHECK(!openxml_blob_data(restored, &actual, &size));
        CHECK(size == length && !memcmp(original, actual, (size_t)size));
        openxml_blob_release(restored);
    }
    openxml_blob_release(before);

    CHECK(!apply_all_equations(doc, NULL, 0));
    CHECK(!openxml_view_acquire(doc, &view));
    openxml_cmd_word_inspect_omml_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.anchor_locator = str("document");
    CHECK(!openxml_word_math_inspect_omml(view, &q, &result, NULL));
    const openxml_result_view_t* rv = openxml_result_as_value(result);
    CHECK(rv && rv->nodes.len > 40);
    openxml_result_release(result);
    openxml_view_release(view);

    CHECK(!openxml_doc_save_flat(doc, &after, NULL));
    CHECK(!openxml_blob_data(after, &actual, &size));
    CHECK(contains(actual, size, "<m:oMathPara"));
    CHECK(contains(actual, size, "-b\xC2\xB1"));
    CHECK(contains(actual, size, "<m:nary>"));
    CHECK(contains(actual, size, "<m:limLow>"));
    CHECK(contains(actual, size, "<m:m>"));
#ifdef TEST_PROTOCOL
    CHECK(!compare_word_math(env, source, actual, size));
#endif
    openxml_blob_release(after);
    openxml_doc_release(doc);
    CHECK(!openxml_env_destroy(env));
    return 0;
}
