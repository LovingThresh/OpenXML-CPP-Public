#include "Protocol.hpp"
#include "OperationIndex.hpp"
#include "JsonValue.hpp"
#include <openxml/fluent/Environment.hpp>

#include <array>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

namespace {
using namespace openxml::protocol;
using namespace std::literals;
constexpr Encoding formats[]{Encoding::Json, Encoding::Cbor, Encoding::MsgPack};
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "protocol:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

std::string_view arguments(uint32_t id) {
    switch (id) {
#include "generated/arguments.inc"
    default: return {};
    }
}
std::string_view text(openxml_str_t s) {
    return s.ptr ? std::string_view(s.ptr, s.byte_len) : std::string_view{};
}
std::string snapshot(openxml_doc_t* doc) {
    uint64_t size{};
    if (openxml_doc_snapshot(doc, nullptr, 0, &size)) return "error";
    std::string xml(static_cast<size_t>(size), '\0');
    if (openxml_doc_snapshot(doc, xml.data(), size, &size)) return "error";
    return xml;
}

struct Observation {
    int status{};
    std::string content, path, style, font, source;
    uint64_t revision{};
    uint32_t category{}, phase{}, retryable{};
    std::array<unsigned char, sizeof(openxml_matrix_write_receipt_t)> receipt{};
    bool operator==(const Observation&) const = default;
};

int observe(const openxml::fluent::Environment& env, const openxml_operation_info_t& op, const void* req,
            Encoding format, std::string_view payload, Observation& seen) {
    auto doc = openxml::fluent::document(env);
    CHECK(doc);
    openxml_view_t* view{};
    CHECK(openxml_view_acquire(doc->get(), &view) == OPENXML_OK);
    openxml::fluent::View pin(view, openxml_view_release);
    openxml_error_t* error{};
    openxml_result_t* result{};
    openxml_edit_receipt_t edit{};
    openxml_matrix_write_receipt_t matrix{};
    edit.revision = matrix.revision = UINT64_MAX;
    const bool is_matrix = op.payload_class == OPENXML_PAYLOAD_CLASS_FAST_PATH_MATRIX;
    void* out = is_matrix ? static_cast<void*>(&matrix) : static_cast<void*>(&edit);
    if (req) {
        seen.status = op.mutates ? openxml_cmd_exec(doc->get(), nullptr, op.op_id, req, out, &error)
                                 : openxml_view_exec(view, op.op_id, req, &result, &error);
    } else {
        seen.status = execute(doc->get(), view, text(op.wire_name), format, payload, op.mutates ? out : &result, &error);
    }
    const bool needs_package = op.op_id == OPENXML_OP_PACKAGE_METADATA_COPY_PACKAGE ||
                               op.op_id == OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML ||
                               op.op_id == OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML ||
                               op.op_id == OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE ||
                               op.op_id == OPENXML_OP_PACKAGE_LIVE_PATCH_INTENT ||
                               op.op_id == OPENXML_OP_WORD_STORIES_READ_STORY ||
                               (op.op_id >= OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH && op.op_id <= OPENXML_OP_WORD_TEXT_REPLACE_TEXTBOX_TEXT) ||
                               (op.op_id >= OPENXML_OP_WORD_MEDIA_ADD_IMAGE && op.op_id <= OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING) ||
                               (op.op_id >= OPENXML_OP_WORD_STRUCTURE_DELETE_BLOCK && op.op_id <= OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS) ||
                               (op.op_id >= OPENXML_OP_WORD_LAYOUT_SET_HEADER_FOOTER && op.op_id <= OPENXML_OP_WORD_LAYOUT_INSPECT_LAYOUT) ||
                               (op.op_id >= OPENXML_OP_WORD_TEMPLATES_FILL_CONTENT_CONTROL && op.op_id <= OPENXML_OP_WORD_TEMPLATES_MANAGE_CUSTOM_XML) ||
                               (op.op_id >= OPENXML_OP_WORD_REVIEW_ADD_COMMENT && op.op_id <= OPENXML_OP_WORD_REVIEW_UPDATE_DOCUMENT_TASK) ||
                               op.op_id == OPENXML_OP_WORD_STYLES_DEFINE_STYLE ||
                               op.op_id == OPENXML_OP_WORD_STYLES_INSPECT_NUMBERING ||
                               op.op_id == OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING ||
                               op.op_id == OPENXML_OP_WORD_STYLES_LIST_FIELDS ||
                               op.op_id == OPENXML_OP_WORD_STYLES_MOVE_FIELD ||
                               op.op_id == OPENXML_OP_WORD_STYLES_UPDATE_FIELD ||
                               op.op_id == OPENXML_OP_WORD_STYLES_VALIDATE_REFERENCES ||
                               op.op_id == OPENXML_OP_WORD_STYLES_ADD_TOC ||
                               op.op_id == OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE ||
                               op.op_id == OPENXML_OP_WORD_STYLES_ADD_CAPTION ||
                               op.op_id == OPENXML_OP_WORD_TABLES_ADD_TABLE ||
                               op.op_id == OPENXML_OP_WORD_TABLES_INSPECT_TABLE ||
                               op.op_id == OPENXML_OP_WORD_TABLES_UPDATE_TABLE_CELLS ||
                               op.op_id == OPENXML_OP_WORD_TABLES_INSERT_TABLE_ROWS ||
                               op.op_id == OPENXML_OP_WORD_TABLES_DELETE_TABLE_ROWS ||
                               op.op_id == OPENXML_OP_WORD_TABLES_DELETE_TABLE_COLUMNS ||
                               op.op_id == OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS ||
                               op.op_id == OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL ||
                               op.op_id == OPENXML_OP_WORD_STYLES_INSPECT_NOTES ||
                               op.op_id == OPENXML_OP_WORD_STYLES_MANAGE_NOTES ||
                               op.op_id == OPENXML_OP_SHEET_CELLS_MERGE_CELLS ||
                               op.op_id == OPENXML_OP_SHEET_CELLS_UNMERGE_CELLS ||
                               op.op_id == OPENXML_OP_SHEET_CELLS_SET_HYPERLINK ||
                               op.op_id == OPENXML_OP_SHEET_CELLS_STREAM_WRITE ||
                               op.op_id == OPENXML_OP_SHEET_CELLS_STREAM_READ ||
                               op.op_id == OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET ||
                               op.op_id == OPENXML_OP_SHEET_WORKBOOK_RENAME_SHEET ||
                               op.op_id == OPENXML_OP_SHEET_WORKBOOK_DELETE_SHEET ||
                               op.op_id == OPENXML_OP_SHEET_WORKBOOK_SET_SHEET_PROPERTIES ||
                               op.op_id == OPENXML_OP_SHEET_WORKBOOK_SET_WORKBOOK_VIEW ||
                               op.op_id == OPENXML_OP_SHEET_WORKBOOK_MOVE_SHEET ||
                               op.op_id == OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET ||
                               op.op_id == OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS ||
                               op.op_id == OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS ||
                               op.op_id == OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE ||
                               op.op_id == OPENXML_OP_SHEET_STRUCTURE_INSERT_COLUMNS ||
                               op.op_id == OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS ||
                               op.op_id == OPENXML_OP_SHEET_STRUCTURE_SET_DIMENSIONS ||
                               op.op_id == OPENXML_OP_SHEET_STRUCTURE_FREEZE_PANES ||
                               op.op_id == OPENXML_OP_SHEET_STRUCTURE_INSPECT_LAYOUT ||
                               op.op_id == OPENXML_OP_SHEET_FORMULAS_SET_FORMULA ||
                               op.op_id == OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN ||
                               op.op_id == OPENXML_OP_SHEET_FORMULAS_CALCULATE ||
                               op.op_id == OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES ||
                               op.op_id == OPENXML_OP_SHEET_FORMULAS_INSPECT_FORMULA ||
                               op.op_id == OPENXML_OP_SHEET_TABLES_ADD_TABLE ||
                               op.op_id == OPENXML_OP_SHEET_TABLES_RESIZE_TABLE ||
                               op.op_id == OPENXML_OP_SHEET_TABLES_RENAME_TABLE ||
                               op.op_id == OPENXML_OP_SHEET_TABLES_BIND_TABLE_DATA ||
                               op.op_id == OPENXML_OP_SHEET_TABLES_READ_TABLE_DATA ||
                               op.op_id == OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER ||
                               op.op_id == OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE ||
                               op.op_id == OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION ||
                               op.op_id == OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT ||
                               op.op_id == OPENXML_OP_SHEET_ANALYSIS_INSPECT_OBJECTS ||
                               op.op_id == OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET ||
                               op.op_id == OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT ||
                               op.op_id == OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES ||
                               op.op_id == OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS ||
                               op.op_id == OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART ||
                               op.op_id == OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE ||
                               op.op_id == OPENXML_OP_SHEET_REVIEW_MEDIA_EXTRACT_IMAGES ||
                               op.op_id == OPENXML_OP_SHEET_REVIEW_MEDIA_INSPECT_CHART ||
                               op.op_id == OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA ||
                               op.op_id == OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE ||
                               op.op_id == OPENXML_OP_SHEET_PIVOT_INSPECT_PIVOT ||
                               op.op_id == OPENXML_OP_SHEET_PIVOT_REFRESH_PIVOT ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_ADD_SLIDE ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_DELETE_SLIDE ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_MOVE_SLIDE ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_SET_SLIDE_HIDDEN ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_LIST_LAYOUTS ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_INSPECT_THEME ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT ||
                               op.op_id == OPENXML_OP_DECK_SLIDES_CLONE_LAYOUT ||
                               op.op_id == OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT ||
                               op.op_id == OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT ||
                               op.op_id == OPENXML_OP_DECK_TEXT_READ_TEXT ||
                               op.op_id == OPENXML_OP_DECK_TEXT_REPLACE_TEXT ||
                               op.op_id == OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX ||
                               op.op_id == OPENXML_OP_DECK_TEXT_FILL_TEMPLATE ||
                               op.op_id == OPENXML_OP_DECK_TEXT_BIND_SLIDE_DATA ||
                               op.op_id == OPENXML_OP_DECK_TEXT_SET_LIST_STYLE ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_FILL ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_SHADOW ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_DELETE_SHAPE ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_GROUP_SHAPES ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_UNGROUP_SHAPE ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_BIND_CONNECTOR ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_ZORDER ||
                               op.op_id == OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA ||
                               op.op_id == OPENXML_OP_DECK_TABLES_ADD_TABLE ||
                               op.op_id == OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS ||
                               op.op_id == OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS ||
                               op.op_id == OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS ||
                               op.op_id == OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS ||
                               op.op_id == OPENXML_OP_DECK_TABLES_INSERT_TABLE_COLUMNS ||
                               op.op_id == OPENXML_OP_DECK_TABLES_DELETE_TABLE_COLUMNS ||
                               op.op_id == OPENXML_OP_DECK_TABLES_INSPECT_TABLE ||
                               op.op_id == OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE ||
                               op.op_id == OPENXML_OP_DECK_MEDIA_CHARTS_REPLACE_IMAGE ||
                               op.op_id == OPENXML_OP_DECK_MEDIA_CHARTS_SET_IMAGE_CROP ||
                               op.op_id == OPENXML_OP_DECK_MEDIA_CHARTS_EXTRACT_IMAGES ||
                               op.op_id == OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT ||
                               op.op_id == OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART ||
                               op.op_id == OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA ||
                               op.op_id == OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_CHART ||
                               op.op_id == OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_SMARTART ||
                               op.op_id == OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART ||
                               op.op_id == OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA ||
                               op.op_id == OPENXML_OP_DECK_READER_READ_SLIDE ||
                               op.op_id == OPENXML_OP_WORD_STORIES_READ_STORY ||
                               op.op_id == OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_SLIDE_NOTES ||
                               op.op_id == OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION ||
                               op.op_id == OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION ||
                               op.op_id == OPENXML_OP_DECK_REVIEW_DELIVERY_INSPECT_ANIMATIONS ||
                               op.op_id == OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION ||
                               op.op_id == OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS;
    if (op.available && needs_package) CHECK(seen.status && seen.status != OPENXML_ERR_UNSUPPORTED_REQUIRED);
    else CHECK((seen.status == 0) == bool(op.available));
    if (seen.status) {
        openxml_error_detail_t detail{};
        CHECK(error && openxml_error_detail(error, &detail) == 0);
        CHECK(detail.code == seen.status && detail.op_id == op.op_id);
        seen.category = detail.category;
        seen.phase = detail.phase;
        seen.path = text(detail.path);
        seen.retryable = detail.retryable;
        openxml_error_release(error);
        CHECK(!result && edit.revision == UINT64_MAX && matrix.revision == UINT64_MAX);
    } else if (!op.mutates) {
        CHECK(!error && result);
        if (op.op_id == OPENXML_OP_WORD_STYLES_INSPECT) {
            auto style = openxml_result_as_word_style(result);
            CHECK(style && text(style->style_id) == "Normal" && style->font_size_pt100 == 1100);
            seen.style = text(style->style_id);
            seen.source = text(style->source_style_id);
            seen.font = text(style->font_family);
        } else {
            auto value = openxml_result_as_value(result);
            CHECK(value && value->hdr.struct_size == sizeof(openxml_result_view_t) && value->nodes.len >= 1);
            seen.style = std::to_string(value->nodes.len) + ":" + std::string(text(value->utf8_pool));
        }
        openxml_result_release(result);
    } else {
        CHECK(!error && !result);
        std::memcpy(seen.receipt.data(), out, is_matrix ? sizeof(matrix) : sizeof(edit));
    }
    uint32_t state{};
    CHECK(!openxml_doc_state(doc->get(), &state, &seen.revision) && state == OPENXML_DOC_STATE_READY);
    seen.content = snapshot(doc->get());
    CHECK(seen.content != "error");
    if (seen.status || !op.mutates) CHECK(!seen.revision && seen.content.empty());
    return 0;
}

int compare_request(const openxml_operation_info_t& op, const void* req, int accepts_empty) {
    auto env = openxml::fluent::environment();
    CHECK(env);
    Observation direct;
    CHECK(!observe(*env, op, req, Encoding::Json, {}, direct));
    const auto name = text(op.wire_name);
    auto with_extra = ParseJson(arguments(op.op_id));
    CHECK(with_extra && with_extra->IsObject());
    with_extra->Set("typo", true);
    for (auto format : formats) {
        auto payload = transcode(Encoding::Json, format, arguments(op.op_id));
        CHECK(payload && validate(name, format, *payload) == 0);
        Observation actual;
        CHECK(!observe(*env, op, nullptr, format, *payload, actual));
        CHECK(actual == direct);
        auto empty = transcode(Encoding::Json, format, "{}");
        CHECK(empty && validate(name, format, *empty) == (accepts_empty ? 0 : OPENXML_ERR_INVALID_ARGUMENT));
        auto extra = transcode(Encoding::Json, format, DumpJson(*with_extra));
        CHECK(extra && validate(name, format, *extra) == OPENXML_ERR_INVALID_ARGUMENT);
    }
    return 0;
}

int binary_vectors() {
    constexpr auto json = R"({"x":[null,false,true,-33,256,"中文",1.5]})"sv;
    constexpr auto cbor = "\xa1\x61x\x87\xf6\xf4\xf5\x38\x20\x19\x01\x00\x66中文\xfb\x3f\xf8\0\0\0\0\0\0"sv;
    constexpr auto msg = "\x81\xa1x\x97\xc0\xc2\xc3\xd0\xdf\xcd\x01\x00\xa6中文\xcb\x3f\xf8\0\0\0\0\0\0"sv;
    CHECK(transcode(Encoding::Json, Encoding::Cbor, json) == cbor);
    CHECK(transcode(Encoding::Cbor, Encoding::MsgPack, cbor) == msg);
    CHECK(transcode(Encoding::MsgPack, Encoding::Json, msg) == json);
    CHECK(transcode(Encoding::Cbor, Encoding::Json, "\xf9\x3e\0"sv) == "1.5");
    CHECK(transcode(Encoding::MsgPack, Encoding::Json, "\xca\x3f\xc0\0\0"sv) == "1.5");
    constexpr auto limits = "[-9223372036854775808,18446744073709551615,1.0,-0.0]"sv;
    for (auto format : formats) {
        auto wire = transcode(Encoding::Json, format, limits);
        CHECK(wire && transcode(format, Encoding::Json, *wire) == limits);
        CHECK(!transcode(format, Encoding::Json, *wire + "x"));
        for (size_t n = 0; n < wire->size(); ++n)
            CHECK(!transcode(format, Encoding::Json, std::string_view(*wire).substr(0, n)));
    }
    for (auto bad : {"\xa2\x61x\x01\x61x\x02"sv, "\xa1\x01\x01"sv, "\x61\xff"sv, "\xf9\x7c\0"sv,
                     "\x5b\xff\xff\xff\xff\xff\xff\xff\xff"sv, "\x9f\xff"sv, "\xc0\x01"sv,
                     "\x3b\x80\0\0\0\0\0\0\0"sv, "\x9a\x7f\xff\xff\xff"sv})
        CHECK(!transcode(Encoding::Cbor, Encoding::Json, bad));
    for (auto bad : {"\x82\xa1x\x01\xa1x\x02"sv, "\x81\xc0\x01"sv, "\xa1\xff"sv, "\xca\x7f\xc0\0\0"sv,
                     "\xc6\xff\xff\xff\xff"sv, "\xdf\xff\xff\xff\xff"sv, "\xc1"sv, "\xd4\0\0"sv})
        CHECK(!transcode(Encoding::MsgPack, Encoding::Json, bad));
    CHECK(!transcode(Encoding::Cbor, Encoding::Json, std::string(130, '\x81') + "\xf6"));
    CHECK(!transcode(Encoding::MsgPack, Encoding::Json, std::string(130, '\x91') + "\xc0"));
    CHECK(!transcode(Encoding::Json, Encoding::Cbor, "18446744073709551616"));
    constexpr auto bytes = "\xa1\x6b""data_base64\x42\0\xff"sv;
    CHECK(transcode(Encoding::Cbor, Encoding::Json, bytes) == R"({"data_base64":"AP8="})");
    CHECK(!validate("package.add_image_resource", Encoding::Cbor, bytes));
    auto bin = transcode(Encoding::Cbor, Encoding::MsgPack, bytes);
    CHECK(bin && !validate("package.add_image_resource", Encoding::MsgPack, *bin));
    CHECK(transcode(Encoding::MsgPack, Encoding::Cbor, *bin) == bytes);
    return 0;
}

template<std::size_t N>
int synthetic_catalog() {
    struct Entry { std::string name; };
    std::array<Entry, N> entries{};
    for (std::size_t i = 0; i < N; ++i) entries[i].name = "test." + std::to_string(i);
    // Same low FNV bits in both the 1024 and 2048 slot tables.
    entries.front().name = "collision.2226";
    entries.back().name = "collision.2608";
    const detail::OperationIndex<N> index(entries);
    static_assert(index.kSlots == (N <= 512 ? 1024 : 2048));
    for (uint32_t i = 0; i < N; ++i) CHECK(index.find(entries, entries[i].name) == i);
    CHECK(index.find(entries, "collision.2701") == UINT32_MAX);
    return 0;
}

int discovery() {
    CHECK(!synthetic_catalog<511>() && !synthetic_catalog<512>() && !synthetic_catalog<513>());
    auto agent = ParseJson(catalog(Catalog::Agent));
    CHECK(agent && agent->Find("count")->AsInt() == 201);
    auto& ops = *agent->Find("operations")->AsArrayPtr();
    CHECK(ops.size() == openxml_operation_count());
    size_t available{};
    for (uint32_t i = 0; i < ops.size(); ++i) {
        auto op = openxml_operation_at(i);
        CHECK(ops[i].Find("op_id")->AsInt() == op->op_id);
        CHECK(ops[i].Find("name")->AsStringView() == text(op->wire_name));
        CHECK(ops[i].Find("available")->AsBool() == bool(op->available));
        CHECK(!ops[i].Find("inputSchema")->Find("additionalProperties")->AsBool(true));
        if (op->available) ++available;
    }
    auto mcp = ParseJson(catalog(Catalog::Mcp));
    CHECK(mcp && mcp->Find("tools")->AsArrayPtr()->size() == available);
    auto word = catalog(Catalog::Agent, Encoding::Json, "word.op:*");
    CHECK(word.contains("word.op:add_paragraph") && !word.contains("sheet.op:set_cells"));
    auto paragraph = catalog(Catalog::Agent, Encoding::Json, "word.op:add_paragraph");
    CHECK(paragraph.contains(R"("count":1,)") && paragraph.contains(R"("text":{"type":"string"})"));
    CHECK(paragraph == catalog(Catalog::Agent, Encoding::Json, "word.add_paragraph"));
    CHECK(catalog(Catalog::Mcp, Encoding::Json, "word.add_paragraph").contains("word.add_paragraph") == bool(OPENXML_ENABLE_WORD));
    CHECK(catalog(Catalog::Agent, Encoding::Json, "nonexistent.op:*").contains("\"count\":0"));
    auto notes = catalog(Catalog::Agent, Encoding::Json, "sheet.op:manage_notes");
    CHECK(notes.contains(R"("enum":["add","update","get","list","delete"])"));
    for (auto kind : {Catalog::Mcp, Catalog::Agent})
        for (auto format : formats)
            CHECK(transcode(format, Encoding::Json, catalog(kind, format)) == catalog(kind));
    return 0;
}

int action_rejections(openxml_doc_t* doc) {
    auto agent = ParseJson(catalog(Catalog::Agent));
    CHECK(agent);
    size_t count{};
    for (const auto& op : *agent->Find("operations")->AsArrayPtr()) {
        if (!op.Find("inputSchema")->Find("properties")->Find("action")) continue;
        ++count;
        const auto name = op.Find("name")->AsStringView();
        auto args = ParseJson(arguments(static_cast<uint32_t>(op.Find("op_id")->AsInt())));
        CHECK(args);
        for (auto& bad : JsonArray{"invalid_action", "", nullptr, false, 1, JsonObject{}}) {
            args->Set("action", bad);
            for (auto format : formats) {
                auto wire = transcode(Encoding::Json, format, DumpJson(*args));
                CHECK(wire && validate(name, format, *wire) == OPENXML_ERR_INVALID_ARGUMENT);
                std::string response;
                CHECK(execute_encoded(doc, nullptr, name, format, *wire, response) == OPENXML_ERR_INVALID_ARGUMENT);
                auto decoded = transcode(format, Encoding::Json, response);
                CHECK(decoded && decoded->contains(R"("path":"/args")"));
            }
        }
    }
    CHECK(count == 21);
    return 0;
}

int ambiguous_arguments(openxml_doc_t* doc) {
    // Keep the original ambiguous and incomplete inputs from test_agent_catalog.py.
    struct Example { std::string_view name, json; };
    constexpr Example examples[] = {
        {"sheet.protect_sheet", R"({"scope":1})"},
        {"sheet.protect_sheet", R"({"scope":null})"},
        {"sheet.protect_sheet", R"({"scope":"workbook","sheet":1})"},
        {"sheet.protect_sheet", R"({"scope":"sheet","lock_structure":true})"},
        {"sheet.protect_sheet", R"({"autofilter":"false"})"},
        {"sheet.insert_rows", R"({"row":0,"count":1})"},
        {"sheet.delete_rows", R"({"row":1,"count":-1})"},
        {"word.fill_content_control", R"({"tag":"client_name","alias":"other","value":"wrong"})"},
        {"word.fill_content_control", R"({"tag":"client_name","text":"A","value":"B"})"},
        {"word.set_text", R"({"block_id":"a","target":{"block_id":"b"},"text":"wrong"})"},
        {"word.set_text", R"({"block_id":"a","text":"wrong","runs":[]})"},
        {"word.inspect_text", R"({"action":"invalid_action"})"},
        {"word.inspect_text", R"({"action":"runs","mode":"stories"})"},
        {"word.merge_documents", R"({"source_base64":"AA==","source_path":"data.docx"})"},
        {"deck.import_slide", R"({"source_base64":"AA==","source_path":"data.pptx"})"},
        {"word.add_caption", R"({"kind":"Figure"})"},
        {"word.add_watermark", R"({"text":"X","resource_id":"Y"})"},
        {"word.manage_custom_xml", R"({"xml":"<x/>","data_base64":"AA=="})"},
        {"word.set_header_footer", R"({"add_page_number":false})"},
        {"word.set_header_footer", R"({"include_page_number":true})"},
        {"package.add_image_resource", R"({"path":"logo.png","data_base64":"AA=="})"},
        {"sheet.add_data_validation", R"({"audit":false})"},
        {"deck.fill_template", R"({"slides":[]})"},
        {"deck.fill_template", R"({"slides":[],"data":{}})"},
        {"sheet.add_data_validation", R"({"range":"A1","items":["x"],"list_range":"B1:B2"})"},
    };
    for (auto [name, json] : examples) {
        const bool enabled = name.starts_with("sheet.") ? bool(OPENXML_ENABLE_SHEET)
            : name.starts_with("deck.") ? bool(OPENXML_ENABLE_DECK)
            : name.starts_with("word.") ? bool(OPENXML_ENABLE_WORD)
            : true;
        for (auto format : formats) {
            auto wire = transcode(Encoding::Json, format, json);
            CHECK(wire);
            if (validate(name, format, *wire) != OPENXML_ERR_INVALID_ARGUMENT) {
                std::fprintf(stderr, "expected rejection for %s %s\n", name.data(), json.data());
                return 1;
            }
            std::string response;
            const int rc = execute_encoded(doc, nullptr, name, format, *wire, response);
            CHECK(enabled ? rc == OPENXML_ERR_INVALID_ARGUMENT
                          : (rc == OPENXML_ERR_INVALID_ARGUMENT || rc == OPENXML_ERR_FEATURE_DISABLED));
            auto decoded = transcode(format, Encoding::Json, response);
            const auto expected_err = std::string(R"("errors":[{"code":)") + std::to_string(rc);
            CHECK(decoded && decoded->contains(R"("result":null)") && decoded->contains(expected_err));
        }
    }
    return 0;
}

int request_errors() {
    auto env = openxml::fluent::environment();
    CHECK(env);
    auto doc = openxml::fluent::document(*env);
    CHECK(doc);
    CHECK(!action_rejections(doc->get()));
    CHECK(!ambiguous_arguments(doc->get()));
    openxml_edit_receipt_t sentinel{};
    sentinel.revision = UINT64_MAX;
    CHECK(execute(doc->get(), nullptr, "word.add_heading", R"({"level":1,"typo":true})", &sentinel)
          == OPENXML_ERR_INVALID_ARGUMENT);
    CHECK(sentinel.revision == UINT64_MAX);
    std::string malformed;
    CHECK(execute_encoded(doc->get(), nullptr, "word.add_heading", Encoding::Json, "{not json", malformed)
          == OPENXML_ERR_INVALID_ARGUMENT);
    CHECK(malformed.contains(R"("status":"failed")") && malformed.contains(R"("path":"/args")"));
    for (auto format : formats) {
        auto check = [&](std::string_view name, std::string_view json, int expected) {
            auto wire = transcode(Encoding::Json, format, json);
            return wire && validate(name, format, *wire) == expected;
        };
        CHECK(check("word.add_paragraph", R"({"runs":[{"a":["中文",1,-5,2.5,true,false,null,""]}]})", 0));
        CHECK(check("word.set_custom_property", R"({"name":"x","value":null})", 0));
        CHECK(check("word.add_paragraph", R"({"runs":[{"a":"\u0001"}]})", OPENXML_ERR_INVALID_UTF8_OR_XML));
        CHECK(check("word.add_paragraph", R"({"text":null})", OPENXML_ERR_INVALID_ARGUMENT));
        CHECK(check("word.add_heading", R"({"level":1,"typo":true})", OPENXML_ERR_INVALID_ARGUMENT));
        CHECK(check("word.add_heading", R"({"level":4294967296})", OPENXML_ERR_INVALID_ARGUMENT));
        CHECK(check("word.add_heading", R"({"level":1.25})", OPENXML_ERR_INVALID_ARGUMENT));
        CHECK(check("word.add_watermark", R"({"text":"A","color":"#00aaFF","opacity":0.5,"width_pt":1.25})", 0));
        CHECK(check("word.add_watermark", R"({"text":"A","color":"12345Z"})", OPENXML_ERR_INVALID_ARGUMENT));
        CHECK(check("word.add_watermark", R"({"text":"A","opacity":1.000001})", OPENXML_ERR_INVALID_ARGUMENT));
        CHECK(check("word.add_table", R"({"col_widths_pt":[12,12.5],"row_heights_pt":[16]})", 0));
        CHECK(check("word.add_table", R"({"col_widths_pt":[1e30]})", OPENXML_ERR_INVALID_ARGUMENT));
        CHECK(check("word.add_table", R"({"row_height_pt":1e20})", OPENXML_ERR_INVALID_ARGUMENT));
        CHECK(check("sheet.insert_rows", R"({"sheet":0,"row":1048576,"count":1})", 0));
        CHECK(check("sheet.insert_rows", R"({"row":1048576,"count":2})", OPENXML_ERR_INVALID_ARGUMENT));
        CHECK(check("sheet.set_autofilter", R"({"clear":"false"})", OPENXML_ERR_INVALID_ARGUMENT));
        CHECK(check("sheet.protect_sheet", R"({"scope":"workbook","lock_structure":true})", 0));
        CHECK(check("package.add_image_resource", R"({"data_base64":"AA=="})", 0));
        CHECK(check("package.add_image_resource", R"({"data_base64":"AB=="})", OPENXML_ERR_INVALID_ARGUMENT));
        CHECK(check("package.add_image_resource", R"({"data_base64":"x==="})", OPENXML_ERR_INVALID_ARGUMENT));
        CHECK(check("package.patch_intent", R"({"host_token":"h","expected_revision":18446744073709551615,"selection_hash":"x"})", 0));

        std::string response;
        auto bad = transcode(Encoding::Json, format, R"({"level":1,"typo":true})");
        CHECK(bad && execute_encoded(doc->get(), nullptr, "word.add_heading", format, *bad, response) == OPENXML_ERR_INVALID_ARGUMENT);
        auto failure = transcode(format, Encoding::Json, response);
        CHECK(failure && failure->contains(R"("status":"failed")") && failure->contains(R"("result":null)"));
        CHECK(failure->contains(R"("errors":[{"code":1001)") && failure->contains(R"("path":"/args")"));
        auto valid = transcode(Encoding::Json, format, R"({"level":1,"text":"Introduction"})");
        CHECK(valid && execute_encoded(doc->get(), nullptr, "word.add_heading", format, *valid, response)
                       == (OPENXML_ENABLE_WORD ? OPENXML_ERR_INVALID_ARGUMENT : OPENXML_ERR_FEATURE_DISABLED));
        failure = transcode(format, Encoding::Json, response);
#if OPENXML_ENABLE_WORD
        CHECK(failure && failure->contains(R"("path":"/doc/command")") && failure->contains(R"("phase":1)"));
#else
        CHECK(failure && failure->contains(R"("path":"/doc/request")") && failure->contains(R"("phase":0)"));
#endif
        CHECK(execute_encoded(doc->get(), nullptr, "word.add_heading", format, {}, response) == OPENXML_ERR_INVALID_ARGUMENT);
        CHECK(execute_encoded(doc->get(), nullptr, "unknown.op", format, *valid, response) == OPENXML_ERR_UNSUPPORTED_REQUIRED);
        CHECK(snapshot(doc->get()).empty());
    }
    uint32_t state{};
    uint64_t revision{};
    CHECK(!openxml_doc_state(doc->get(), &state, &revision) && revision == 0 && state == OPENXML_DOC_STATE_READY);
    return 0;
}

int encoded_receipts() {
    auto env = openxml::fluent::environment();
    CHECK(env);
    for (auto format : formats) {
        auto doc = openxml::fluent::document(*env);
        CHECK(doc);
        std::string response;
#if OPENXML_ENABLE_WORD
        openxml_view_t* view{};
        CHECK(!openxml_view_acquire(doc->get(), &view));
        const auto style = transcode(Encoding::Json, format, R"({"target_locator":"run:0","include_chain":false})");
        CHECK(style && !execute_encoded(nullptr, view, "word.styles.inspect", format, *style, response));
        auto json = transcode(format, Encoding::Json, response);
        CHECK(json && json->contains(R"("style_id":"Normal")") && json->contains(R"("source_style_id":null)"));
        auto stale = transcode(Encoding::Json, format, R"({"target_locator":"run:1"})");
        CHECK(stale && execute_encoded(nullptr, view, "word.styles.inspect", format, *stale, response) == OPENXML_ERR_STALE_LOCATOR);
        json = transcode(format, Encoding::Json, response);
        CHECK(json && json->contains(R"("result":null)") && json->contains(R"("path":"/view/word/style")"));
        openxml_view_release(view);
        auto cols = transcode(Encoding::Json, format,
            R"({"table_locator":"table:0","insert_at_col0":0,"col_count":1,"initial_cell_texts":["A&中"]})");
        CHECK(cols && !execute_encoded(doc->get(), nullptr, "word.insert_table_columns", format, *cols, response));
        CHECK(snapshot(doc->get()).contains("A&amp;中"));
        CHECK(transcode(format, Encoding::Json, response) ==
              R"({"status":"ok","code":0,"result":{"revision":1,"changed":1},"errors":[]})");
        const auto saved = snapshot(doc->get());
        auto wrong = transcode(Encoding::Json, format, R"({"table_locator":"table:0","insert_at_col0":0,"col_count":1,"extra":0})");
        CHECK(wrong && execute_encoded(doc->get(), nullptr, "word.insert_table_columns", format, *wrong, response)
              == OPENXML_ERR_INVALID_ARGUMENT);
        uint32_t state{};
        uint64_t rev{};
        CHECK(!openxml_doc_state(doc->get(), &state, &rev) && rev == 1 && state == OPENXML_DOC_STATE_READY);
        CHECK(snapshot(doc->get()) == saved);
#endif
#if OPENXML_ENABLE_SHEET
        auto matrix = [&](std::string_view mode, int boolean, int expected) {
            const auto args = std::string(R"({"sheet_locator":"sheet:0","cells":[{"kind":"TEXT","text_or_formula":"AgentLayer"},{"kind":"BOOL","bool_val":)")
                + std::to_string(boolean) + R"(}],"start_row0":0,"start_col0":0,"row_count":1,"col_count":2,"exec_mode":")"
                + std::string(mode) + R"("})";
            auto wire = transcode(Encoding::Json, format, args);
            return wire && execute_encoded(doc->get(), nullptr, "sheet.cells.write_matrix", format, *wire, response) == expected;
        };
        const auto before = snapshot(doc->get());
        CHECK(matrix("DRY_RUN", 1, 0) && snapshot(doc->get()) == before);
        CHECK(matrix("ATOMIC", 2, OPENXML_ERR_INVALID_ARGUMENT) && snapshot(doc->get()) == before);
        auto decoded = transcode(format, Encoding::Json, response);
        CHECK(decoded && decoded->contains(R"("processed":0,"failed_index0":1)") && decoded->contains(R"("phase":1)"));
        CHECK(matrix("INCREMENTAL", 2, OPENXML_ERR_INVALID_ARGUMENT));
        decoded = transcode(format, Encoding::Json, response);
        CHECK(decoded && decoded->contains(R"("processed":1,"failed_index0":1)") && snapshot(doc->get()).contains("AgentLayer"));
        CHECK(matrix("ATOMIC", 1, 0));
        decoded = transcode(format, Encoding::Json, response);
        CHECK(decoded && decoded->contains(R"("processed":2,"failed_index0":null)") && decoded->contains(R"("errors":[])"));
        auto sheet = [&](std::string_view op, std::string_view args, openxml_view_t* pin = nullptr) {
            auto wire = transcode(Encoding::Json, format, args);
            return wire && !execute_encoded(doc->get(), pin, op, format, *wire, response);
        };
        CHECK(sheet("sheet.append_rows", R"({"sheet":0,"start_col":2,"values":[["stored",true,null]]})"));
        CHECK(sheet("sheet.copy_range", R"({"source":"B2:D2","destination":"A3"})"));
        CHECK(sheet("sheet.clear_range", R"({"range":"B2"})"));
        openxml_view_t* grid{};
        CHECK(!openxml_view_acquire(doc->get(), &grid));
        CHECK(sheet("sheet.read_range", R"({"range":"A2:C3"})", grid));
        openxml_view_release(grid);
        decoded = transcode(format, Encoding::Json, response);
        CHECK(decoded && decoded->contains(R"("rows":[[null,null,true],["stored",true,null]])"));
#endif
    }
    CHECK(!openxml_env_destroy(env->release()));
    return 0;
}
} // namespace

extern "C" int compare_protocol_request(const openxml_operation_info_t* info, const void* request, int accepts_empty) {
    if (!compare_request(*info, request, accepts_empty)) return 0;
    std::fprintf(stderr, "wire name: %s\n", info->wire_name.ptr);
    return 1;
}

int test_protocol() {
    CHECK(!binary_vectors());
    CHECK(!request_errors());
    CHECK(!discovery());
    CHECK(!encoded_receipts());
    return 0;
}
