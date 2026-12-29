/* Compile a consumer as C11. Exercise the typed wrappers on the same DOCX as the legacy field tests. */
#include <openxml/c/openxml_abi.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "fields:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define INIT(req, bits) do { (req).hdr.struct_size = sizeof(req); (req).present_bits[0] = (bits); } while (0)

static openxml_str_t str(const char* s) {
    openxml_str_t value = {0};
    value.ptr = s;
    value.byte_len = (uint32_t)strlen(s);
    return value;
}

static const openxml_value_node_t* find(const openxml_result_view_t* v, const char* key, unsigned index) {
    const openxml_value_node_t* nodes = v->nodes.ptr;
    for (uint32_t i = 0; i < v->nodes.len; ++i) {
        const openxml_value_node_t* n = nodes + i;
        if (n->key_len == strlen(key) && !memcmp(v->utf8_pool.ptr + n->key_offset, key, n->key_len) &&
            !index--) return n;
    }
    return NULL;
}

static int number(const openxml_result_view_t* v, const char* key, int expected) {
    const openxml_value_node_t* n = find(v, key, 0);
    return n && n->integer_value == expected;
}

static int matches(const openxml_result_view_t* v, const char* key, unsigned index, const char* expected) {
    const openxml_value_node_t* n = find(v, key, index);
    return n && n->kind == OPENXML_VALUE_KIND_TEXT && n->text_len == strlen(expected) &&
           !memcmp(v->utf8_pool.ptr + n->text_offset, expected, n->text_len);
}

static int fields(openxml_view_t* view, int edited) {
    static const char* caches[] = {"42.3.1", "(ii)", "(a)", "42.3.1 Scope of Work", "41.0.0", "42.3.1",
                                  "Error! Reference source not found.", "", "42.3.1", "43.3.1", "Line1Line2", "42.3.1"};
    openxml_cmd_word_list_fields_t query = {0};
    openxml_result_t* result = NULL;
    INIT(query, 0);
    CHECK(!openxml_word_styles_list_fields(view, &query, &result, NULL));
    const openxml_result_view_t* v = openxml_result_as_value(result);
    CHECK(v && number(v, "count", 12));
    for (unsigned i = 0; i < 12; ++i) {
        char id[12];
        snprintf(id, sizeof id, "f:%u", i);
        const char* expected = caches[i];
        if (edited && i < 2) expected = caches[1 - i];
        if (edited && i == 3) expected = "42.3.1";
        if (edited && i == 4) expected = "43.3.1";
        CHECK(matches(v, "field_id", i, id) && matches(v, "field_type", i, "REF"));
        CHECK(matches(v, "cached_text", i, expected));
        CHECK(find(v, "is_complex", i) && find(v, "is_complex", i)->integer_value == (i != 5));
    }
    openxml_result_release(result);
    INIT(query, 3);
    query.block_id = str("10000003");
    query.field_type = str("ref");
    CHECK(!openxml_word_styles_list_fields(view, &query, &result, NULL));
    v = openxml_result_as_value(result);
    CHECK(v && number(v, "count", edited ? 2 : 3));
    CHECK(matches(v, "cached_text", 0, "42.3.1") && matches(v, "cached_text", edited ? 1 : 2, "(a)"));
    openxml_result_release(result);
    return 0;
}

static int references(openxml_view_t* view, int edited) {
    for (int detailed = 0; detailed <= 1; ++detailed) {
        openxml_cmd_word_validate_references_t check = {0};
        openxml_result_t* result = NULL;
        INIT(check, 1);
        check.check_stale_labels = detailed ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
        CHECK(!openxml_word_styles_validate_references(view, &check, &result, NULL));
        const openxml_result_view_t* v = openxml_result_as_value(result);
        CHECK(v && number(v, "valid", 0) && number(v, "broken_count", 1));
        CHECK(number(v, "total_fields", 12) && number(v, "empty_count", 1));
        const unsigned stale = detailed && !edited ? 2 : 0;
        CHECK(number(v, "stale_count", stale));
        CHECK(matches(v, "kind", stale, "broken_bookmark") && matches(v, "target", stale, "_RefMissing"));
        CHECK(matches(v, "kind", stale + 1, "empty_cached_result"));
        if (stale) CHECK(matches(v, "field_id", 0, "f:3") && matches(v, "field_id", 1, "f:4"));
        openxml_result_release(result);
    }
    return 0;
}

static int repair(openxml_env_t* env) {
    static const char flat[] =
        "<pkg:package xmlns:pkg=\"http://schemas.microsoft.com/office/2006/xmlPackage\">"
        "<pkg:part pkg:name=\"/word/document.xml\" "
        "pkg:contentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\">"
        "<pkg:xmlData><x:document xmlns:x=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
        "<x:body><x:p><x:bookmarkStart x:id=\"5\" x:name=\"Here\"/><x:r><x:t>Alpha</x:t></x:r>"
        "<x:bookmarkEnd x:id=\"5\"/></x:p><x:p><x:r><x:t>ABC DEF ABC</x:t></x:r></x:p>"
        "<x:p><x:fldSimple x:instr=\"REF Here\"><x:r><x:t>old</x:t></x:r></x:fldSimple>"
        "<x:fldSimple x:instr=\"REF Nowhere\"><x:r><x:t>?</x:t></x:r></x:fldSimple></x:p>"
        "<x:sectPr/></x:body></x:document></pkg:xmlData></pkg:part></pkg:package>";
    openxml_doc_t* doc = NULL;
    openxml_view_t* view = NULL;
    openxml_edit_receipt_t receipt = {0};
    openxml_cmd_word_validate_references_t check = {0};
    openxml_cmd_word_list_fields_t list = {0};
    openxml_cmd_word_move_field_t move = {0};
    openxml_cmd_word_update_field_t update = {0};
    openxml_result_t* result = NULL;
    const openxml_result_view_t* v;
    CHECK(!openxml_doc_open_flat(env, flat, sizeof(flat) - 1, 0, NULL, &doc));
    CHECK(!openxml_view_acquire(doc, &view));
    INIT(list, 2);
    CHECK(openxml_word_styles_list_fields(view, &list, &result, NULL) == OPENXML_ERR_INVALID_ARGUMENT && !result);
    INIT(check, 0);
    CHECK(!openxml_word_styles_validate_references(view, &check, &result, NULL));
    v = openxml_result_as_value(result);
    CHECK(number(v, "total_fields", 2) && number(v, "stale_count", 1) && number(v, "broken_count", 1));
    CHECK(matches(v, "target", 0, "Here") && matches(v, "target", 1, "Nowhere"));
    openxml_result_release(result);
    openxml_view_release(view);

    INIT(update, 5);
    update.field_id = str("f:0");
    update.instruction = str("REF Here");
    update.target_bookmark = str("Here");
    CHECK(openxml_word_styles_update_field(doc, NULL, &update, &receipt, NULL) == OPENXML_ERR_INVALID_ARGUMENT);
    INIT(update, 12);
    update.cached_text = str("Alpha");
    CHECK(!openxml_word_styles_update_field(doc, NULL, &update, &receipt, NULL) && receipt.revision == 1);
    INIT(update, 11);
    openxml_str_t sw = str("\\h");
    update.switches.ptr = &sw;
    update.switches.len = 1;
    update.switches.elem_stride = sizeof(sw);
    update.field_id = str("p:2:f1");
    CHECK(!openxml_word_styles_update_field(doc, NULL, &update, &receipt, NULL) && receipt.revision == 2);

    INIT(move, 9);
    move.field_id = str("f:1");
    move.block_id = str("p:1");
    move.occurrence = 3;
    CHECK(openxml_word_styles_move_field(doc, NULL, &move, &receipt, NULL) == OPENXML_ERR_INVALID_ARGUMENT);
    INIT(move, 15);
    move.position = str("before_text");
    move.anchor_text = str("ABC");
    CHECK(openxml_word_styles_move_field(doc, NULL, &move, &receipt, NULL) == OPENXML_ERR_STALE_LOCATOR);
    move.occurrence = 2;
    CHECK(!openxml_word_styles_move_field(doc, NULL, &move, &receipt, NULL) && receipt.revision == 3);
    CHECK(!openxml_view_acquire(doc, &view));
    INIT(list, 1);
    list.block_id = str("p:1");
    CHECK(!openxml_word_styles_list_fields(view, &list, &result, NULL));
    v = openxml_result_as_value(result);
    CHECK(number(v, "count", 1) && matches(v, "field_id", 0, "f:0"));
    CHECK(matches(v, "instruction", 0, "REF Here \\h") && matches(v, "cached_text", 0, "Alpha"));
    openxml_result_release(result);
    CHECK(!openxml_word_styles_validate_references(view, &check, &result, NULL));
    v = openxml_result_as_value(result);
    CHECK(number(v, "valid", 1) && number(v, "broken_count", 0) && number(v, "stale_count", 0));
    CHECK(number(v, "total_fields", 2) && number(v, "empty_count", 0));
    openxml_result_release(result);
    openxml_view_release(view);
    openxml_doc_release(doc);
    return 0;
}

int main(int argc, char** argv) {
    unsigned char bytes[65536];
    CHECK(argc == 2);
    FILE* file = fopen(argv[1], "rb");
    CHECK(file);
    size_t size = fread(bytes, 1, sizeof bytes, file);
    CHECK(size && feof(file) && !ferror(file));
    fclose(file);
    openxml_env_t* env = NULL;
    openxml_doc_t* doc = NULL;
    openxml_view_t* pinned = NULL;
    CHECK(!openxml_env_create(NULL, &env));
    CHECK(!openxml_doc_open_zip(env, bytes, size, NULL, &doc));
    CHECK(!openxml_view_acquire(doc, &pinned));
    CHECK(!fields(pinned, 0));
    CHECK(!references(pinned, 0));
    openxml_edit_receipt_t receipt = {0};
    openxml_cmd_word_update_field_t update = {0};
    /* An explicit evaluation must preserve the numbered label even when it is stale. */
    INIT(update, 32);
    update.field_id = str("f:3");
    update.evaluate = OPENXML_TRIBOOL_YES;
    CHECK(!openxml_word_styles_update_field(doc, NULL, &update, &receipt, NULL));
    CHECK(receipt.changed == 0 && receipt.revision == 0);
    openxml_view_t* current = NULL;
    CHECK(!openxml_view_acquire(doc, &current));
    CHECK(!fields(current, 0) && !references(current, 0));
    openxml_view_release(current);
    INIT(update, 16);
    update.field_id = str("f:3");
    update.extract_trailing_text = str("not a suffix");
    CHECK(openxml_word_styles_update_field(doc, NULL, &update, &receipt, NULL) == OPENXML_ERR_TX_CONFLICT);
    update.extract_trailing_text = str(" Scope of Work");
    CHECK(!openxml_word_styles_update_field(doc, NULL, &update, &receipt, NULL) && receipt.revision == 1);
    INIT(update, 8);
    update.field_id = str("10000004:f1");
    update.cached_text = str("43.3.1");
    CHECK(!openxml_word_styles_update_field(doc, NULL, &update, &receipt, NULL) && receipt.revision == 2);
    openxml_cmd_word_move_field_t move = {0};
    INIT(move, 3);
    move.field_id = str("10000003:f1");
    move.position = str("start");
    move.block_id = str("absent");
    CHECK(openxml_word_styles_move_field(doc, NULL, &move, &receipt, NULL) == OPENXML_ERR_STALE_LOCATOR);
    move.block_id = str("10000002");
    CHECK(!openxml_word_styles_move_field(doc, NULL, &move, &receipt, NULL) && receipt.revision == 3);
    CHECK(!fields(pinned, 0) && !references(pinned, 0));
    openxml_view_release(pinned);
    openxml_blob_lease_t* saved = NULL;
    CHECK(!openxml_doc_save_zip(doc, &saved, NULL));
    openxml_doc_release(doc);
    const void* data = NULL;
    uint64_t len = 0;
    CHECK(!openxml_blob_data(saved, &data, &len));
    CHECK(!openxml_doc_open_zip(env, data, len, NULL, &doc));
    openxml_blob_release(saved);
    CHECK(!openxml_view_acquire(doc, &pinned));
    CHECK(!fields(pinned, 1) && !references(pinned, 1));
    openxml_view_release(pinned);
    openxml_doc_release(doc);
    CHECK(!repair(env));
    CHECK(!openxml_env_destroy(env));
    return 0;
}
