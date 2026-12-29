/* This consumer constructs preorder node pools without linking to a codec. */
#include <openxml/c/openxml_abi.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "templates:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define INIT(req, bits) do { (req).hdr.struct_size = sizeof(req); (req).present_bits[0] = (bits); } while (0)

static openxml_str_t str(const char* text) {
    openxml_str_t s = {0};
    s.ptr = text;
    s.byte_len = (uint32_t)strlen(text);
    return s;
}

typedef struct { openxml_value_node_t node; uint64_t padding; } Slot;

static openxml_value_tree_t tree(Slot* nodes, uint32_t count, const char* pool) {
    openxml_value_tree_t t = {0};
    INIT(t, 0);
    t.nodes.ptr = nodes;
    t.nodes.len = count;
    t.nodes.elem_stride = sizeof(Slot);
    t.utf8_pool = str(pool);
    return t;
}

static void set(Slot* s, uint32_t parent, uint8_t kind, uint32_t offset, uint32_t length) {
    s->node.parent_idx = parent;
    s->node.kind = kind;
    s->node.key_offset = offset;
    s->node.key_len = length;
}

static int apply_word_templates(openxml_doc_t* doc, openxml_tx_t* tx, int mismatch) {
    openxml_edit_receipt_t receipt = {0};
    Slot data[5] = {0}, rows[8] = {0}, record[3] = {0}, scalar[1] = {0};
    openxml_value_tree_t fields = tree(data, 5, "clientnameA&Bflags");
    openxml_value_tree_t tables = tree(rows, 8, "tasksownerid");
    openxml_value_tree_t records = tree(record, 3, "CompanyOpen");
    openxml_value_tree_t value = tree(scalar, 1, " Ready ");
    openxml_cmd_word_fill_template_t fill = {0};
    openxml_cmd_word_add_content_control_t add = {0};
    openxml_cmd_word_fill_content_control_t control = {0};
    openxml_cmd_word_mail_merge_t merge = {0};
    openxml_cmd_word_manage_custom_xml_t xml = {0};

    set(data, UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, 0, 0);
    set(data+1, 0, OPENXML_VALUE_KIND_OBJECT, 0, 6);
    set(data+2, 1, OPENXML_VALUE_KIND_TEXT, 6, 4);
    data[2].node.text_offset = 10;
    data[2].node.text_len = 3;
    set(data+3, 1, OPENXML_VALUE_KIND_ARRAY, 13, 5);
    set(data+4, 3, OPENXML_VALUE_KIND_BOOL, 0, 0);
    data[4].node.integer_value = 1;
    set(rows, UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, 0, 0);
    set(rows+1, 0, OPENXML_VALUE_KIND_ARRAY, 0, 5);
    for (uint32_t i = 2; i < 8; i += 3) {
        set(rows+i, 1, OPENXML_VALUE_KIND_OBJECT, 0, 0);
        set(rows+i+1, i, OPENXML_VALUE_KIND_OBJECT, 5, 5);
        set(rows+i+2, i+1, OPENXML_VALUE_KIND_INTEGER, 10, 2);
        rows[i+2].node.integer_value = i == 2 ? 17 : 29;
    }
    INIT(fill, 19);
    fill.data = &fields;
    fill.tables = &tables;
    if (mismatch) {
        fill.expected_count = 5;
        CHECK(openxml_word_templates_fill_template(doc, tx, &fill, &receipt, NULL) == OPENXML_ERR_TX_CONFLICT);
        /* A failed command aborts its enclosing transaction. */
        fill.expected_count = 4;
        CHECK(openxml_word_templates_fill_template(doc, tx, &fill, &receipt, NULL) == OPENXML_ERR_STALE_LOCATOR);
        return 0;
    }
    fill.expected_count = 4;
    CHECK(!openxml_word_templates_fill_template(doc, tx, &fill, &receipt, NULL));
    CHECK(receipt.changed == 4 && (tx || receipt.revision == 1));

    INIT(add, 5);
    add.tag = str("status");
    add.alias = str("State");
    add.text = str("pending");
    CHECK(!openxml_word_templates_add_content_control(doc, tx, &add, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 2));
    INIT(control, 6);
    set(scalar, UINT32_MAX, OPENXML_VALUE_KIND_TEXT, 0, 0);
    scalar[0].node.text_len = 7;
    control.alias = add.alias;
    control.value = &value;
    control.expected_count = 1;
    CHECK(!openxml_word_templates_fill_content_control(doc, tx, &control, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 3));

    INIT(merge, 0);
    set(record, UINT32_MAX, OPENXML_VALUE_KIND_ARRAY, 0, 0);
    set(record+1, 0, OPENXML_VALUE_KIND_OBJECT, 0, 0);
    set(record+2, 1, OPENXML_VALUE_KIND_TEXT, 0, 7);
    record[2].node.text_offset = 7;
    record[2].node.text_len = 4;
    merge.data = &records;
    CHECK(!openxml_word_templates_mail_merge(doc, tx, &merge, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 4));

    INIT(xml, 1);
    xml.xml = str("<client id=\"17\"/>");
    CHECK(!openxml_word_templates_manage_custom_xml(doc, tx, &xml, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 5));
    xml.present_bits[0] = 4;
    xml.action = OPENXML_WORD_ACTION_MANAGE_CUSTOM_XML_LIST;
    CHECK(!openxml_word_templates_manage_custom_xml(doc, tx, &xml, &receipt, NULL));
    CHECK(receipt.changed == 1 && (tx || receipt.revision == 5));
    return 0;
}

static const char source[] =
    "<p:package xmlns:p=\"http://schemas.microsoft.com/office/2006/xmlPackage\">"
    "<p:part p:name=\"/word/document.xml\" "
    "p:contentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\">"
    "<p:xmlData><x:document xmlns:x=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
    "<x:body><x:p><x:r><x:t>{{client.name}}/{{client.flags.0}}</x:t></x:r></x:p>"
    "<x:tbl><x:tr><x:tc><x:p><x:r><x:t>{{tasks.owner.id}}</x:t></x:r></x:p></x:tc></x:tr></x:tbl>"
    "<x:p><x:fldSimple x:instr=\" MERGEFIELD Company \"><x:r><x:t>old</x:t></x:r></x:fldSimple></x:p>"
    "<x:sectPr/></x:body></x:document></p:xmlData></p:part></p:package>";

static int contains(const void* data, uint64_t size, const char* expected) {
    const size_t len = strlen(expected);
    for (uint64_t i = 0; i + len <= size; ++i)
        if (!memcmp((const char*)data+i, expected, len)) return 1;
    return 0;
}

#ifdef TEST_PROTOCOL
int compare_word_templates(openxml_env_t* env, const char* source, const void* data, uint64_t size);
#endif

int main(void) {
    openxml_env_t* env = NULL;
    openxml_doc_t* doc = NULL;
    openxml_tx_t* tx = NULL;
    openxml_blob_lease_t *before = NULL, *restored = NULL, *after = NULL;
    const void *original = NULL, *actual = NULL;
    uint64_t length = 0, size = 0;
    CHECK(!openxml_env_create(NULL, &env));
    CHECK(!openxml_doc_open_flat(env, source, sizeof(source)-1, 0, NULL, &doc));
    CHECK(!openxml_doc_save_flat(doc, &before, NULL));
    CHECK(!openxml_blob_data(before, &original, &length));
    for (int retry = 0; retry < 2; ++retry) {
        CHECK(!openxml_tx_begin(doc, NULL, &tx));
        CHECK(!apply_word_templates(doc, tx, !retry));
        openxml_tx_release(tx);
        CHECK(!openxml_doc_save_flat(doc, &restored, NULL));
        CHECK(!openxml_blob_data(restored, &actual, &size));
        CHECK(size == length && !memcmp(original, actual, (size_t)size));
        openxml_blob_release(restored);
    }
    openxml_blob_release(before);
    CHECK(!apply_word_templates(doc, NULL, 0));
    CHECK(!openxml_doc_save_flat(doc, &after, NULL));
    CHECK(!openxml_blob_data(after, &actual, &size));
    CHECK(contains(actual, size, ">A&amp;B/true<") && !contains(actual, size, "{{"));
    CHECK(contains(actual, size, ">17<") && contains(actual, size, ">29<"));
    CHECK(contains(actual, size, "> Ready <") && contains(actual, size, ">Open<"));
    CHECK(contains(actual, size, "customXml/item1.xml") && contains(actual, size, "client id=\"17\""));
#ifdef TEST_PROTOCOL
    CHECK(!compare_word_templates(env, source, actual, size));
#endif
    openxml_blob_release(after);
    openxml_doc_release(doc);
    CHECK(!openxml_env_destroy(env));
    return 0;
}
