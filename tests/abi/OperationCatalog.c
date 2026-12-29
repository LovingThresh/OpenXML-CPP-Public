/* Exercise the same C11 header a consumer receives, without the protocol. */
#include <openxml/c/openxml_sheet_fast.h>
#include <openxml/c/openxml_stream.h>
#include <openxml/c/openxml_render_view.h>
#include <openxml/c/openxml_session.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (0)

static openxml_str_t string_value(const char* text) {
    openxml_str_t value = {0};
    value.ptr = text;
    value.byte_len = (uint32_t)strlen(text);
    return value;
}

static int equals(openxml_str_t value, const char* expected) {
    return !value.reserved && value.byte_len == strlen(expected) &&
           (!value.byte_len || !memcmp(value.ptr, expected, value.byte_len));
}

static int enabled_domain(uint32_t id) {
    return (id >> 24) == 1 ? OPENXML_ENABLE_WORD : (id >> 24) == 2 ? OPENXML_ENABLE_SHEET :
           (id >> 24) == 3 ? OPENXML_ENABLE_DECK : 1;
}

static int execute(openxml_doc_t* doc, const openxml_view_t* view,
                   const openxml_operation_info_t* info, const void* req, int expected) {
    openxml_error_t* error = NULL;
    openxml_result_t* result = NULL;
    openxml_edit_receipt_t edit = {0};
    openxml_matrix_write_receipt_t matrix = {0};
    edit.revision = matrix.revision = UINT64_MAX;
    void* out = info->payload_class == OPENXML_PAYLOAD_CLASS_FAST_PATH_MATRIX ? (void*)&matrix : (void*)&edit;
    int code = info->mutates ? openxml_cmd_exec(doc, NULL, info->op_id, req, out, &error)
                             : openxml_view_exec(view, info->op_id, req, &result, &error);
    CHECK(code == expected && !result && edit.revision == UINT64_MAX && matrix.revision == UINT64_MAX);
    openxml_error_detail_t detail = {0};
    CHECK(error && openxml_error_detail(error, &detail) == OPENXML_OK);
    CHECK(detail.code == code && detail.op_id == info->op_id && detail.phase == OPENXML_ERROR_PHASE_PREFLIGHT);
    openxml_error_release(error);
    return 0;
}

#ifdef TEST_PROTOCOL
int compare_protocol_request(const openxml_operation_info_t* info, const void* request, int accepts_empty);
#endif

static int exercise(openxml_doc_t* doc, const openxml_view_t* view, uint32_t index, uint32_t id,
                    int write, int accepts_empty, const char* key, const char* legacy, const char* type,
                    void* req, uint32_t size) {
    const openxml_operation_info_t* info = openxml_operation_at(index);
    CHECK(info && info->op_id == id && info->request_size == size && info->mutates == write);
    CHECK(info->request_min_size <= info->request_size && info->request_min_size >= 24 &&
          info->min_abi_minor <= OPENXML_ABI_MINOR);
    CHECK(equals(info->op_key, key) && equals(info->legacy_name, legacy) && equals(info->request_type, type));
    CHECK(info->partition.byte_len && info->wire_name.byte_len);
    CHECK((info->payload_class == OPENXML_PAYLOAD_CLASS_C_ARENA_RESULT) == !write);
    CHECK(!index || openxml_operation_at(index - 1)->op_id < id);
    const int enabled = enabled_domain(id);
    const int live = id == OPENXML_OP_WORD_TABLE_INSERT_COLUMNS || id == OPENXML_OP_WORD_MATH_INSERT_OMML ||
                     id == OPENXML_OP_WORD_MATH_INSPECT_OMML ||
                     id == OPENXML_OP_WORD_STORIES_READ_STORY ||
                     id == OPENXML_OP_WORD_STYLES_INSPECT || (id >= OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH && id <= OPENXML_OP_WORD_TEXT_REPLACE_TEXTBOX_TEXT) ||
                     (id >= OPENXML_OP_WORD_MEDIA_ADD_IMAGE && id <= OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING) ||
                     (id >= OPENXML_OP_WORD_STRUCTURE_DELETE_BLOCK && id <= OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS) ||
                     (id >= OPENXML_OP_WORD_LAYOUT_SET_HEADER_FOOTER && id <= OPENXML_OP_WORD_LAYOUT_INSPECT_LAYOUT) ||
                     (id >= OPENXML_OP_WORD_TEMPLATES_FILL_CONTENT_CONTROL && id <= OPENXML_OP_WORD_TEMPLATES_MANAGE_CUSTOM_XML) ||
                     (id >= OPENXML_OP_WORD_REVIEW_ADD_COMMENT && id <= OPENXML_OP_WORD_REVIEW_UPDATE_DOCUMENT_TASK) ||
                     id == OPENXML_OP_WORD_STYLES_DEFINE_STYLE ||
                     id == OPENXML_OP_WORD_STYLES_INSPECT_NUMBERING || id == OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING ||
                     id == OPENXML_OP_WORD_STYLES_LIST_FIELDS || id == OPENXML_OP_WORD_STYLES_MOVE_FIELD ||
                     id == OPENXML_OP_WORD_STYLES_UPDATE_FIELD || id == OPENXML_OP_WORD_STYLES_VALIDATE_REFERENCES ||
                     id == OPENXML_OP_WORD_STYLES_ADD_TOC || id == OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE ||
                     id == OPENXML_OP_WORD_STYLES_ADD_CAPTION || id == OPENXML_OP_WORD_STYLES_INSPECT_NOTES ||
                     id == OPENXML_OP_WORD_STYLES_MANAGE_NOTES || id == OPENXML_OP_WORD_TABLES_ADD_TABLE ||
                     id == OPENXML_OP_WORD_TABLES_INSPECT_TABLE || id == OPENXML_OP_WORD_TABLES_UPDATE_TABLE_CELLS ||
                     id == OPENXML_OP_WORD_TABLES_INSERT_TABLE_ROWS || id == OPENXML_OP_WORD_TABLES_DELETE_TABLE_ROWS ||
                     id == OPENXML_OP_WORD_TABLES_DELETE_TABLE_COLUMNS || id == OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS ||
                     id == OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL ||
                     id == OPENXML_OP_SHEET_CELLS_WRITE_MATRIX ||
                     id == OPENXML_OP_SHEET_CELLS_APPEND_ROWS || id == OPENXML_OP_SHEET_CELLS_CLEAR_RANGE ||
                     id == OPENXML_OP_SHEET_CELLS_COPY_RANGE || id == OPENXML_OP_SHEET_CELLS_READ_RANGE ||
                     id == OPENXML_OP_SHEET_CELLS_MERGE_CELLS || id == OPENXML_OP_SHEET_CELLS_UNMERGE_CELLS ||
                     id == OPENXML_OP_SHEET_CELLS_MOVE_RANGE || id == OPENXML_OP_SHEET_CELLS_SET_HYPERLINK ||
                     id == OPENXML_OP_SHEET_CELLS_FILL_TEMPLATE || id == OPENXML_OP_SHEET_CELLS_REPLACE_TEXT ||
                     id == OPENXML_OP_SHEET_CELLS_STREAM_WRITE || id == OPENXML_OP_SHEET_CELLS_STREAM_READ ||
                     id == OPENXML_OP_SHEET_FORMATTING_SET_STYLE ||
                     id == OPENXML_OP_SHEET_FORMATTING_SET_NUMBER_FORMAT ||
                     id == OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES ||
                     id == OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET ||
                     id == OPENXML_OP_SHEET_WORKBOOK_RENAME_SHEET ||
                     id == OPENXML_OP_SHEET_WORKBOOK_DELETE_SHEET ||
                     id == OPENXML_OP_SHEET_WORKBOOK_SET_SHEET_PROPERTIES ||
                     id == OPENXML_OP_SHEET_WORKBOOK_SET_WORKBOOK_VIEW ||
                     id == OPENXML_OP_SHEET_WORKBOOK_MOVE_SHEET ||
                     id == OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET ||
                     id == OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS ||
                     id == OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS ||
                     id == OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE ||
                     id == OPENXML_OP_SHEET_STRUCTURE_INSERT_COLUMNS ||
                     id == OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS ||
                     id == OPENXML_OP_SHEET_STRUCTURE_SET_DIMENSIONS ||
                     id == OPENXML_OP_SHEET_STRUCTURE_FREEZE_PANES ||
                     id == OPENXML_OP_SHEET_STRUCTURE_INSPECT_LAYOUT ||
                     id == OPENXML_OP_SHEET_FORMULAS_SET_FORMULA ||
                     id == OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN ||
                     id == OPENXML_OP_SHEET_FORMULAS_CALCULATE ||
                     id == OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES ||
                     id == OPENXML_OP_SHEET_FORMULAS_INSPECT_FORMULA ||
                     id == OPENXML_OP_SHEET_TABLES_ADD_TABLE ||
                     id == OPENXML_OP_SHEET_TABLES_RESIZE_TABLE ||
                     id == OPENXML_OP_SHEET_TABLES_RENAME_TABLE ||
                     id == OPENXML_OP_SHEET_TABLES_BIND_TABLE_DATA ||
                     id == OPENXML_OP_SHEET_TABLES_READ_TABLE_DATA ||
                     id == OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER ||
                     id == OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE ||
                     id == OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION ||
                     id == OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT ||
                     id == OPENXML_OP_SHEET_ANALYSIS_INSPECT_OBJECTS ||
                     id == OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET ||
                     id == OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT ||
                     id == OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES ||
                     id == OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS ||
                     id == OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART ||
                     id == OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE ||
                     id == OPENXML_OP_SHEET_REVIEW_MEDIA_EXTRACT_IMAGES ||
                     id == OPENXML_OP_SHEET_REVIEW_MEDIA_INSPECT_CHART ||
                     id == OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA ||
                     id == OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE ||
                     id == OPENXML_OP_SHEET_PIVOT_INSPECT_PIVOT ||
                     id == OPENXML_OP_SHEET_PIVOT_REFRESH_PIVOT ||
                     id == OPENXML_OP_PACKAGE_METADATA_GET_CORE_PROPERTIES ||
                     id == OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES ||
                     id == OPENXML_OP_PACKAGE_METADATA_REMOVE_PERSONAL_INFO ||
                     id == OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS ||
                     id == OPENXML_OP_PACKAGE_METADATA_COPY_PACKAGE ||
                     id == OPENXML_OP_PACKAGE_INSPECT_VALIDATE ||
                     id == OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS ||
                     id == OPENXML_OP_PACKAGE_INSPECT_LIST_PARTS ||
                     id == OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML ||
                     id == OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML ||
                     id == OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE ||
                     id == OPENXML_OP_PACKAGE_LIVE_PATCH_INTENT ||
                     id == OPENXML_OP_DECK_SLIDES_ADD_SLIDE ||
                     id == OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE ||
                     id == OPENXML_OP_DECK_SLIDES_DELETE_SLIDE ||
                     id == OPENXML_OP_DECK_SLIDES_MOVE_SLIDE ||
                     id == OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE ||
                     id == OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE ||
                     id == OPENXML_OP_DECK_SLIDES_SET_SLIDE_HIDDEN ||
                     id == OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND ||
                     id == OPENXML_OP_DECK_SLIDES_LIST_LAYOUTS ||
                     id == OPENXML_OP_DECK_SLIDES_INSPECT_THEME ||
                     id == OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE ||
                     id == OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS ||
                     id == OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT ||
                     id == OPENXML_OP_DECK_SLIDES_CLONE_LAYOUT ||
                     id == OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT ||
                     id == OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT ||
                     id == OPENXML_OP_DECK_TEXT_READ_TEXT ||
                     id == OPENXML_OP_DECK_TEXT_REPLACE_TEXT ||
                     id == OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX ||
                     id == OPENXML_OP_DECK_TEXT_FILL_TEMPLATE ||
                     id == OPENXML_OP_DECK_TEXT_BIND_SLIDE_DATA ||
                     id == OPENXML_OP_DECK_TEXT_SET_LIST_STYLE ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_FILL ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_SHADOW ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_DELETE_SHAPE ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_GROUP_SHAPES ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_UNGROUP_SHAPE ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_BIND_CONNECTOR ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_ZORDER ||
                     id == OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA ||
                     id == OPENXML_OP_DECK_TABLES_ADD_TABLE ||
                     id == OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS ||
                     id == OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS ||
                     id == OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS ||
                     id == OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS ||
                     id == OPENXML_OP_DECK_TABLES_INSERT_TABLE_COLUMNS ||
                     id == OPENXML_OP_DECK_TABLES_DELETE_TABLE_COLUMNS ||
                     id == OPENXML_OP_DECK_TABLES_INSPECT_TABLE ||
                     id == OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE ||
                     id == OPENXML_OP_DECK_MEDIA_CHARTS_REPLACE_IMAGE ||
                     id == OPENXML_OP_DECK_MEDIA_CHARTS_SET_IMAGE_CROP ||
                     id == OPENXML_OP_DECK_MEDIA_CHARTS_EXTRACT_IMAGES ||
                     id == OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT ||
                     id == OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART ||
                     id == OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA ||
                     id == OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_CHART ||
                     id == OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_SMARTART ||
                     id == OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART ||
                     id == OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA ||
                     id == OPENXML_OP_DECK_READER_READ_SLIDE ||
                     id == OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_SLIDE_NOTES ||
                     id == OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION ||
                     id == OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION ||
                     id == OPENXML_OP_DECK_REVIEW_DELIVERY_INSPECT_ANIMATIONS ||
                     id == OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION ||
                     id == OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS;
    CHECK(info->available == (enabled && live));
    CHECK(openxml_cmd_validate(id, req, size) == OPENXML_OK);
#ifdef TEST_PROTOCOL
    CHECK(!compare_protocol_request(info, req, accepts_empty));
#endif
    CHECK(openxml_cmd_validate(id, NULL, size) == OPENXML_ERR_INVALID_ARGUMENT);
    CHECK(openxml_cmd_validate(id, req, size - 1) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    if (!info->available)
        CHECK(!execute(doc, view, info, req, enabled ? OPENXML_ERR_UNSUPPORTED_REQUIRED : OPENXML_ERR_FEATURE_DISABLED));

    openxml_hdr_t* hdr = req;
    hdr->flags = 1;
    CHECK(openxml_cmd_validate(id, req, size) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    CHECK(!execute(doc, view, info, req, enabled ? OPENXML_ERR_ABI_STRUCT_MISMATCH : OPENXML_ERR_FEATURE_DISABLED));
    hdr->flags = 0;
    hdr->struct_size = size - 1;
    CHECK(openxml_cmd_validate(id, req, size) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    memset(req, 0, size);
    hdr->struct_size = size;
    const int empty = accepts_empty ? OPENXML_OK : OPENXML_ERR_INVALID_ARGUMENT;
    CHECK(openxml_cmd_validate(id, req, size) == empty);
    if (!accepts_empty && enabled) CHECK(!execute(doc, view, info, req, empty));
    return 0;
}

static int catalog_requests(openxml_doc_t* doc, const openxml_view_t* view) {
    uint32_t index = 0;
    openxml_value_node_t node = {0}, array = {0};
    openxml_value_tree_t object_tree = {0}, array_tree = {0};
    node.parent_idx = array.parent_idx = UINT32_MAX;
    node.kind = OPENXML_VALUE_KIND_OBJECT;
    array.kind = OPENXML_VALUE_KIND_ARRAY;
    object_tree.hdr.struct_size = sizeof(object_tree);
    object_tree.nodes.ptr = &node;
    object_tree.nodes.elem_stride = sizeof(node);
    object_tree.nodes.len = 1;
    array_tree = object_tree;
    array_tree.nodes.ptr = &array;
    openxml_value_node_t matrix_nodes[3] = {array, array, {0}};
    matrix_nodes[1].parent_idx = 0;
    matrix_nodes[2].parent_idx = 1;
    matrix_nodes[2].kind = OPENXML_VALUE_KIND_INTEGER;
    matrix_nodes[2].integer_value = 1;
    openxml_value_tree_t matrix_tree = array_tree;
    matrix_tree.nodes.ptr = matrix_nodes;
    matrix_tree.nodes.len = 3;
    openxml_bounds_t bounds = {0};
    bounds.hdr.struct_size = sizeof(bounds);
    openxml_omml_node_t equation[2] = {
        {0, 0, UINT32_MAX, 1, UINT32_MAX, 0, 0, UINT32_MAX, 0},
        {1, 1, 0, UINT32_MAX, UINT32_MAX, 0, 1, UINT32_MAX, 0}
    };
    openxml_omml_tree_t math = {0};
    math.hdr.struct_size = sizeof(math);
    math.nodes.ptr = equation;
    math.nodes.elem_stride = sizeof(*equation);
    math.nodes.len = 2;
    math.utf8_pool = string_value("x");
    openxml_cell_value_t cell = {0};
    openxml_str_t text = string_value("x");
    openxml_slice_t cells = {0}, strings = {0}, bytes = {0};
    cells.ptr = &cell;
    cells.elem_stride = sizeof(cell);
    strings.ptr = &text;
    strings.elem_stride = sizeof(text);
    bytes.ptr = "x";
    bytes.elem_stride = 1;
    cells.len = strings.len = bytes.len = 1;
#define REJECT_FIELD(id, type, mutate) do { \
    type bad = q; \
    mutate; \
    const int refusal = openxml_cmd_validate(id, &bad, sizeof(bad)); \
    const openxml_operation_info_t* op = openxml_operation_at(index); \
    CHECK(refusal != OPENXML_OK && op && op->op_id == id); \
    CHECK(!execute(doc, view, op, &bad, enabled_domain(id) ? refusal : OPENXML_ERR_FEATURE_DISABLED)); \
} while (0)
#define EXERCISE(id, write, empty, key, legacy, type) \
    CHECK(!exercise(doc, view, index++, id, write, empty, key, legacy, type, &q, sizeof(q)))
#include "generated/catalog.inc"
#undef EXERCISE
#undef REJECT_FIELD
    CHECK(index == 201 && openxml_operation_count() == index && !openxml_operation_at(index));
    CHECK(openxml_cmd_validate(0, NULL, 0) == OPENXML_ERR_UNSUPPORTED_REQUIRED);
    return 0;
}

static int invalid_fields(openxml_doc_t* doc, const openxml_view_t* view) {
    openxml_cmd_package_add_image_resource_t image = {0};
    image.hdr.struct_size = sizeof(image);
    image.present_bits[0] = 3;
    image.path = string_value("file");
    image.data.ptr = "image";
    image.data.len = 5;
    image.data.elem_stride = 1;
    openxml_edit_receipt_t edit = {0};
    CHECK(openxml_package_resources_add_image_resource(doc, NULL, &image, &edit, NULL) == OPENXML_ERR_INVALID_ARGUMENT);
    image.present_bits[0] = 1;
    CHECK(openxml_cmd_validate(OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, &image, sizeof(image)) == 0);
    image.data.elem_stride = 0;
    CHECK(openxml_cmd_validate(OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, &image, sizeof(image)) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    openxml_result_t* result = NULL;
    CHECK(openxml_view_exec(view, OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, &image, &result, NULL)
          == OPENXML_ERR_INVALID_ARGUMENT && !result);
    openxml_cmd_package_list_parts_t list = {0};
    list.hdr.struct_size = sizeof(list);
    list.present_bits[0] = 1;
    list.prefix = string_value("\xc0\x80");
    CHECK(openxml_package_inspect_list_parts(view, &list, &result, NULL) == OPENXML_ERR_INVALID_UTF8_OR_XML && !result);
    CHECK(openxml_cmd_exec(doc, NULL, OPENXML_OP_PACKAGE_INSPECT_LIST_PARTS, &list, &edit, NULL) == OPENXML_ERR_INVALID_ARGUMENT);
    list.prefix = string_value("word/");
    CHECK(openxml_cmd_validate(OPENXML_OP_PACKAGE_INSPECT_LIST_PARTS, &list, sizeof(list)) == 0);

    openxml_cmd_word_fill_template_t fill = {0};
    openxml_value_tree_t tree = {0};
    openxml_value_node_t nodes[3] = {0};
    fill.hdr.struct_size = sizeof(fill);
    fill.present_bits[0] = 1;
    fill.data = &tree;
    tree.hdr.struct_size = sizeof(tree);
    tree.nodes.ptr = nodes;
    tree.nodes.len = 3;
    tree.nodes.elem_stride = sizeof(*nodes);
    tree.utf8_pool = string_value("a\xc2\xb1");
    nodes[0].parent_idx = UINT32_MAX;
    nodes[1].key_len = 1;
    nodes[1].kind = OPENXML_VALUE_KIND_ARRAY;
    nodes[2].parent_idx = 1;
    nodes[2].kind = OPENXML_VALUE_KIND_TEXT;
    nodes[2].text_offset = 1;
    nodes[2].text_len = 2;
#define VALIDATE_TREE() openxml_cmd_validate(OPENXML_OP_WORD_TEMPLATES_FILL_TEMPLATE, &fill, sizeof(fill))
    CHECK(VALIDATE_TREE() == 0);
    nodes[2].text_len = 1;
    CHECK(VALIDATE_TREE() == OPENXML_ERR_INVALID_ARGUMENT);
    nodes[2].text_len = 2;
    nodes[2].parent_idx = 2;
    CHECK(VALIDATE_TREE() == OPENXML_ERR_INVALID_ARGUMENT);
    nodes[2].parent_idx = 1;
    nodes[0].kind = OPENXML_VALUE_KIND_ARRAY;
    nodes[1].key_len = 0;
    CHECK(VALIDATE_TREE() == OPENXML_ERR_INVALID_ARGUMENT);
    nodes[0].kind = OPENXML_VALUE_KIND_OBJECT;
    nodes[1].key_len = 1;
    CHECK(VALIDATE_TREE() == 0);
#undef VALIDATE_TREE
    return 0;
}

/* Independently authored alternatives from the legacy argument tests. */
static int argument_choices(void) {
#define EXPECT(op, request, code) CHECK(openxml_cmd_validate(OPENXML_OP_##op, &(request), sizeof(request)) == (code))
    openxml_value_node_t nodes[2] = {0};
    openxml_value_tree_t list = {0};
    nodes[0].parent_idx = UINT32_MAX;
    nodes[0].kind = OPENXML_VALUE_KIND_ARRAY;
    nodes[1].kind = OPENXML_VALUE_KIND_TEXT;
    list.hdr.struct_size = sizeof(list);
    list.nodes.ptr = nodes;
    list.nodes.elem_stride = sizeof(*nodes);
    list.nodes.len = 1;

    openxml_cmd_word_set_text_t edit = {0};
    edit.hdr.struct_size = sizeof(edit);
    edit.block_id = string_value("p:0");
    edit.text = string_value("x");
    edit.runs = &list;
    edit.present_bits[0] = 2;
    EXPECT(WORD_TEXT_SET_TEXT, edit, OPENXML_OK);
    edit.present_bits[0] = 6;
    EXPECT(WORD_TEXT_SET_TEXT, edit, OPENXML_ERR_INVALID_ARGUMENT);
    edit.present_bits[0] = 4;
    EXPECT(WORD_TEXT_SET_TEXT, edit, OPENXML_OK);

    openxml_cmd_deck_fill_template_t deck = {0};
    deck.hdr.struct_size = sizeof(deck);
    deck.slides = &list;
    deck.present_bits[0] = 2;
    EXPECT(DECK_TEXT_FILL_TEMPLATE, deck, OPENXML_ERR_INVALID_ARGUMENT);
    openxml_value_node_t object = {0};
    object.parent_idx = UINT32_MAX;
    openxml_value_tree_t data = list;
    data.nodes.ptr = &object;
    deck.data = &data;
    deck.present_bits[0] = 3;
    EXPECT(DECK_TEXT_FILL_TEMPLATE, deck, OPENXML_ERR_INVALID_ARGUMENT);
    deck.present_bits[0] = 1;
    EXPECT(DECK_TEXT_FILL_TEMPLATE, deck, OPENXML_OK);

    openxml_cmd_sheet_add_data_validation_t rule = {0};
    rule.hdr.struct_size = sizeof(rule);
    rule.present_bits[0] = 1u << 12;
    rule.audit = OPENXML_TRIBOOL_NO;
    EXPECT(SHEET_ANALYSIS_ADD_DATA_VALIDATION, rule, OPENXML_ERR_INVALID_ARGUMENT);
    rule.audit = OPENXML_TRIBOOL_YES;
    EXPECT(SHEET_ANALYSIS_ADD_DATA_VALIDATION, rule, OPENXML_OK);
    list.nodes.len = 2;
    rule.range = string_value("A1");
    rule.items = &list;
    rule.list_range = string_value("B1:B2");
    rule.present_bits[0] = 2 | 8 | 16;
    EXPECT(SHEET_ANALYSIS_ADD_DATA_VALIDATION, rule, OPENXML_ERR_INVALID_ARGUMENT);
    rule.present_bits[0] = 2 | 8;
    EXPECT(SHEET_ANALYSIS_ADD_DATA_VALIDATION, rule, OPENXML_OK);

    openxml_cmd_word_add_caption_t caption = {0};
    caption.hdr.struct_size = sizeof(caption);
    caption.kind = string_value("Figure");
    caption.present_bits[0] = 1;
    EXPECT(WORD_STYLES_ADD_CAPTION, caption, OPENXML_ERR_INVALID_ARGUMENT);
    caption.description = string_value("Example");
    caption.present_bits[0] = 3;
    EXPECT(WORD_STYLES_ADD_CAPTION, caption, OPENXML_OK);

    openxml_cmd_word_fill_content_control_t control = {0};
    control.hdr.struct_size = sizeof(control);
    control.tag = string_value("client_name");
    control.alias = string_value("other");
    control.value = &data;
    control.present_bits[0] = 3;
    EXPECT(WORD_TEMPLATES_FILL_CONTENT_CONTROL, control, OPENXML_ERR_INVALID_ARGUMENT);
    control.present_bits[0] = 1;
    EXPECT(WORD_TEMPLATES_FILL_CONTENT_CONTROL, control, OPENXML_OK);

    openxml_cmd_word_add_watermark_t mark = {0};
    mark.hdr.struct_size = sizeof(mark);
    mark.text = string_value("X");
    mark.source_resource = string_value("Y");
    mark.present_bits[0] = 5;
    EXPECT(WORD_LAYOUT_ADD_WATERMARK, mark, OPENXML_ERR_INVALID_ARGUMENT);
    mark.present_bits[0] = 4;
    EXPECT(WORD_LAYOUT_ADD_WATERMARK, mark, OPENXML_OK);

    openxml_cmd_word_manage_custom_xml_t xml = {0};
    xml.hdr.struct_size = sizeof(xml);
    xml.xml = string_value("<x/>");
    xml.data.ptr = "x";
    xml.data.len = xml.data.elem_stride = 1;
    xml.present_bits[0] = 3;
    EXPECT(WORD_TEMPLATES_MANAGE_CUSTOM_XML, xml, OPENXML_ERR_INVALID_ARGUMENT);
    xml.present_bits[0] = 4;
    xml.action = OPENXML_WORD_ACTION_MANAGE_CUSTOM_XML_LIST;
    EXPECT(WORD_TEMPLATES_MANAGE_CUSTOM_XML, xml, OPENXML_OK);

    openxml_cmd_word_merge_documents_t merge = {0};
    merge.hdr.struct_size = sizeof(merge);
    merge.source_data = xml.data;
    merge.source_path = string_value("data.docx");
    merge.present_bits[0] = 3;
    EXPECT(WORD_STRUCTURE_MERGE_DOCUMENTS, merge, OPENXML_ERR_INVALID_ARGUMENT);
    merge.present_bits[0] = 2;
    EXPECT(WORD_STRUCTURE_MERGE_DOCUMENTS, merge, OPENXML_OK);

    openxml_cmd_deck_import_slide_t slide = {0};
    slide.hdr.struct_size = sizeof(slide);
    slide.source_data = xml.data;
    slide.source_path = string_value("data.pptx");
    slide.present_bits[0] = 3;
    EXPECT(DECK_SLIDES_IMPORT_SLIDE, slide, OPENXML_ERR_INVALID_ARGUMENT);
    slide.present_bits[0] = 2;
    EXPECT(DECK_SLIDES_IMPORT_SLIDE, slide, OPENXML_OK);

    openxml_cmd_sheet_protect_sheet_t protection = {0};
    protection.hdr.struct_size = sizeof(protection);
    protection.scope = OPENXML_SHEET_PROTECTION_SCOPE_WORKBOOK;
    protection.sheet_locator = string_value("sheet:1");
    protection.lock_structure = OPENXML_TRIBOOL_YES;
    protection.present_bits[0] = 3;
    EXPECT(SHEET_PRINT_PROTECT_PROTECT_SHEET, protection, OPENXML_ERR_INVALID_ARGUMENT);
    protection.present_bits[0] = 1 | 16;
    EXPECT(SHEET_PRINT_PROTECT_PROTECT_SHEET, protection, OPENXML_OK);
    protection.scope = OPENXML_SHEET_PROTECTION_SCOPE_SHEET;
    EXPECT(SHEET_PRINT_PROTECT_PROTECT_SHEET, protection, OPENXML_ERR_INVALID_ARGUMENT);
    protection.present_bits[0] = 3;
    EXPECT(SHEET_PRINT_PROTECT_PROTECT_SHEET, protection, OPENXML_OK);

    openxml_cmd_sheet_delete_rows_t rows = {0};
    rows.hdr.struct_size = sizeof(rows);
    rows.present_bits[0] = 6;
    rows.index_row0 = 1048575;
    rows.count = 2;
    EXPECT(SHEET_STRUCTURE_DELETE_ROWS, rows, OPENXML_ERR_INVALID_ARGUMENT);
    rows.count = UINT32_MAX;
    EXPECT(SHEET_STRUCTURE_DELETE_ROWS, rows, OPENXML_ERR_INVALID_ARGUMENT);
    rows.count = 1;
    EXPECT(SHEET_STRUCTURE_DELETE_ROWS, rows, OPENXML_OK);
#undef EXPECT
    return 0;
}

#if OPENXML_ENABLE_SHEET
static int matrix_anchors(openxml_doc_t* doc) {
    static const char* const invalid[] = {"", "invalid", "A0", "not-A1", "A1:B2", "Sheet1!A1",
                                          "A01", "XFE1", "XFD1048577", "A999999999"};
    openxml_sheet_matrix_write_req_t req = {0};
    openxml_matrix_write_receipt_t receipt = {0};
    openxml_cell_value_t cell = {0};
    openxml_view_t* view = NULL;
    openxml_result_t* result = NULL;
    req.hdr.struct_size = sizeof(req);
    req.sheet_locator = string_value("sheet:0");
    req.cells.ptr = &cell;
    req.cells.len = req.row_count = req.col_count = 1;
    req.cells.elem_stride = sizeof(cell);
    cell.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
    cell.number_val = 17;
    CHECK(!openxml_sheet_matrix_anchor(&req, string_value("A1")));
    CHECK(!openxml_sheet_write_matrix(doc, NULL, &req, &receipt, NULL, NULL));
    CHECK(!openxml_sheet_matrix_anchor(&req, string_value("xfd1048576")));
    CHECK(req.start_row0 == 1048575 && req.start_col0 == 16383);
    cell.number_val = 999;
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        int code = openxml_sheet_matrix_anchor(&req, string_value(invalid[i]));
        if (!code) code = openxml_sheet_write_matrix(doc, NULL, &req, &receipt, NULL, NULL);
        CHECK(code == OPENXML_ERR_INVALID_ARGUMENT);
        CHECK(req.start_row0 == 1048575 && req.start_col0 == 16383);
    }
    CHECK(!openxml_sheet_write_matrix(doc, NULL, &req, &receipt, NULL, NULL));
    CHECK(!openxml_view_acquire(doc, &view));
    CHECK(openxml_sheet_read_matrix(view, req.sheet_locator, 1048575, 16383, 2, 1, &result, NULL)
          == OPENXML_ERR_INVALID_ARGUMENT && !result);
    for (unsigned i = 0; i < 2; ++i) {
        CHECK(!openxml_sheet_read_matrix(view, req.sheet_locator, i * 1048575, i * 16383, 1, 1, &result, NULL));
        const openxml_result_view_t* data = openxml_result_as_value(result);
        CHECK(data && data->revision == 2 && data->nodes.len == 6);
        const openxml_value_node_t* nodes = data->nodes.ptr;
        CHECK(nodes[5].kind == OPENXML_VALUE_KIND_NUMBER && nodes[5].number_value == (i ? 999 : 17));
        openxml_result_release(result);
    }
    openxml_view_release(view);
    return 0;
}

static int pooled_whitespace(openxml_env_t* env) {
    openxml_doc_t* doc = NULL;
    openxml_view_t* view = NULL;
    openxml_result_t* result = NULL;
    openxml_sheet_matrix_write_req_t req = {0};
    openxml_matrix_write_receipt_t receipt = {0};
    openxml_cell_value_t cell = {0};
    const char* value = " a\rb&1234567890123456789\r\n";
    CHECK(!openxml_doc_create(env, &doc));
    req.hdr.struct_size = sizeof(req);
    req.sheet_locator = string_value("sheet:0");
    req.cells.ptr = &cell;
    req.cells.len = req.row_count = req.col_count = 1;
    req.cells.elem_stride = sizeof(cell);
    cell.kind = OPENXML_CELL_VALUE_KIND_TEXT;
    cell.text_or_formula = string_value(value);
    CHECK(!openxml_sheet_write_matrix(doc, NULL, &req, &receipt, NULL, NULL));
    CHECK(!openxml_view_acquire(doc, &view));
    CHECK(!openxml_sheet_read_matrix(view, req.sheet_locator, 0, 0, 1, 1, &result, NULL));
    const openxml_result_view_t* data = openxml_result_as_value(result);
    CHECK(data && data->nodes.len == 6);
    const openxml_value_node_t* nodes = data->nodes.ptr;
    CHECK(nodes[5].kind == OPENXML_VALUE_KIND_TEXT && nodes[5].text_len == strlen(value));
    CHECK(!memcmp(data->utf8_pool.ptr + nodes[5].text_offset, value, nodes[5].text_len));
    openxml_result_release(result);
    openxml_view_release(view);
    openxml_doc_release(doc);
    return 0;
}
#endif

int test_operation_catalog(void) {
    openxml_env_t* env = NULL;
    openxml_doc_t* doc = NULL;
    openxml_view_t* view = NULL;
    uint32_t state;
    uint64_t before, after;
    CHECK(!openxml_env_create(NULL, &env) && !openxml_doc_create(env, &doc));
    CHECK(!openxml_view_acquire(doc, &view));
    CHECK(!openxml_doc_state(doc, &state, &before));
    CHECK(!catalog_requests(doc, view));
    CHECK(!invalid_fields(doc, view));
    CHECK(!argument_choices());
    CHECK(!openxml_doc_state(doc, &state, &after) && before == after && state == OPENXML_DOC_STATE_READY);
    openxml_view_release(view);
#if OPENXML_ENABLE_SHEET
    CHECK(!matrix_anchors(doc));
    CHECK(!pooled_whitespace(env));
#endif
    openxml_doc_release(doc);
    CHECK(!openxml_env_destroy(env));
    return 0;
}
