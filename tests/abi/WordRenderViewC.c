/**
 * @file WordRenderViewC.c
 * @brief Pure C11 verification of WordprocessingML render view helpers and BlobLease acquisition.
 */

#include <openxml/c/openxml_render_view.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "WordRenderViewC:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

static openxml_str_t cstr(const char* s) {
    openxml_str_t out = {0};
    out.ptr = s;
    out.byte_len = (uint32_t)strlen(s);
    return out;
}

int main(void) {
    static const char kFlat[] =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<pkg:package xmlns:pkg=\"http://schemas.microsoft.com/office/2006/xmlPackage\">"
        "<pkg:part pkg:name=\"/_rels/.rels\" pkg:contentType=\"application/vnd.openxmlformats-package.relationships+xml\">"
        "<pkg:xmlData><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
        "</Relationships></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/word/_rels/document.xml.rels\" pkg:contentType=\"application/vnd.openxmlformats-package.relationships+xml\">"
        "<pkg:xmlData><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rImg\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/pic.png\"/>"
        "<Relationship Id=\"rSvg\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/pic.svg\"/>"
        "</Relationships></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/word/media/pic.png\" pkg:contentType=\"image/png\">"
        "<pkg:binaryData>iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR412P4z8AAAAMBAQAY3Y2wAAAAAElFTkSuQmCC</pkg:binaryData></pkg:part>"
        "<pkg:part pkg:name=\"/word/media/pic.svg\" pkg:contentType=\"image/svg+xml\">"
        "<pkg:xmlData><svg xmlns=\"http://www.w3.org/2000/svg\" width=\"8\" height=\"8\"/></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/word/document.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\">"
        "<pkg:xmlData><w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\""
        " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\""
        " xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\""
        " xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\""
        " xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\""
        " xmlns:asvg=\"http://schemas.microsoft.com/office/drawing/2016/SVG/main\">"
        "<w:body><w:p><w:r><w:t>Pure C11</w:t></w:r>"
        "<w:r><w:drawing><wp:inline><wp:extent cx=\"12700\" cy=\"12700\"/>"
        "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
        "<pic:pic><pic:blipFill><a:blip r:embed=\"rImg\"><a:extLst>"
        "<a:ext uri=\"{96DAC541-7B7A-43D3-8B79-37D633B846F1}\"><asvg:svgBlip r:embed=\"rSvg\"/></a:ext>"
        "</a:extLst></a:blip></pic:blipFill></pic:pic></a:graphicData></a:graphic>"
        "</wp:inline></w:drawing></w:r></w:p><w:sectPr/></w:body></w:document></pkg:xmlData></pkg:part>"
        "</pkg:package>";

    openxml_env_t* env = NULL;
    openxml_doc_t* doc = NULL;
    openxml_view_t* view = NULL;
    openxml_word_render_query_t q;
    openxml_word_render_query_init(&q);
    openxml_word_render_query_set_story(&q, OPENXML_WORD_STORY_SCOPE_BODY);
    openxml_word_render_query_set_part(&q, cstr("word/document.xml"));
    openxml_word_render_query_set_section(&q, 0);
    openxml_word_render_query_set_window(&q, 0, 10);
    openxml_word_render_query_set_flags(&q, 1, 1, 1, 1);

    CHECK(openxml_env_create(NULL, &env) == OPENXML_OK);
    CHECK(openxml_doc_open_flat(env, kFlat, strlen(kFlat), OPENXML_SESSION_PACKAGE, NULL, &doc) == OPENXML_OK);
    CHECK(openxml_view_acquire(doc, &view) == OPENXML_OK);

    openxml_result_t* r = NULL;
    CHECK(openxml_view_project_word_styles(view, &q, &r, NULL) == OPENXML_OK);
    CHECK(openxml_result_as_word_styles(r) != NULL);
    (void)openxml_word_styles_theme_color_at(openxml_result_as_word_styles(r), 0);
    (void)openxml_word_styles_entry_at(openxml_result_as_word_styles(r), 0);
    openxml_result_release(r);

    CHECK(openxml_view_project_word_numbering(view, &q, &r, NULL) == OPENXML_OK);
    CHECK(openxml_result_as_word_numbering(r) != NULL);
    (void)openxml_word_numbering_def_at(openxml_result_as_word_numbering(r), 0);
    (void)openxml_word_numbering_level_at(openxml_result_as_word_numbering(r), 0);
    (void)openxml_word_numbering_item_at(openxml_result_as_word_numbering(r), 0);
    openxml_result_release(r);

    CHECK(openxml_view_project_word_layout(view, &q, &r, NULL) == OPENXML_OK);
    CHECK(openxml_word_layout_section_at(openxml_result_as_word_layout(r), 0) != NULL);
    (void)openxml_word_layout_story_ref_at(openxml_result_as_word_layout(r), 0);
    openxml_result_release(r);

    CHECK(openxml_view_project_word_tables(view, &q, &r, NULL) == OPENXML_OK);
    CHECK(openxml_result_as_word_tables(r) != NULL);
    (void)openxml_word_tables_table_at(openxml_result_as_word_tables(r), 0);
    (void)openxml_word_tables_grid_col_at(openxml_result_as_word_tables(r), 0);
    (void)openxml_word_tables_row_at(openxml_result_as_word_tables(r), 0);
    (void)openxml_word_tables_cell_at(openxml_result_as_word_tables(r), 0);
    openxml_result_release(r);

    CHECK(openxml_view_project_word_text(view, &q, &r, NULL) == OPENXML_OK);
    CHECK(openxml_word_text_paragraph_at(openxml_result_as_word_text(r), 0) != NULL);
    CHECK(openxml_word_text_run_at(openxml_result_as_word_text(r), 0) != NULL);
    openxml_result_release(r);

    CHECK(openxml_view_project_word_fields(view, &q, &r, NULL) == OPENXML_OK);
    CHECK(openxml_result_as_word_fields(r) != NULL);
    (void)openxml_word_fields_field_at(openxml_result_as_word_fields(r), 0);
    openxml_result_release(r);

    CHECK(openxml_view_project_word_bookmarks(view, &q, &r, NULL) == OPENXML_OK);
    CHECK(openxml_result_as_word_bookmarks(r) != NULL);
    (void)openxml_word_bookmarks_bookmark_at(openxml_result_as_word_bookmarks(r), 0);
    openxml_result_release(r);

    CHECK(openxml_view_project_word_media(view, &q, &r, NULL) == OPENXML_OK);
    const openxml_word_render_media_view_t* mv = openxml_result_as_word_media(r);
    const openxml_word_render_media_item_t* mi = openxml_word_media_item_at(mv, 0);
    CHECK(mi != NULL && mi->has_svg == 1);
    openxml_blob_lease_t* png_lease = NULL;
    openxml_blob_lease_t* svg_lease = NULL;
    CHECK(openxml_word_media_acquire_blob(view, mi, &png_lease, NULL) == OPENXML_OK);
    CHECK(openxml_word_media_acquire_svg_blob(view, mi, &svg_lease, NULL) == OPENXML_OK);
    openxml_blob_release(svg_lease);
    openxml_blob_release(png_lease);
    openxml_result_release(r);

    openxml_view_release(view);
    openxml_doc_release(doc);
    CHECK(openxml_env_destroy(env) == OPENXML_OK);
    return 0;
}
