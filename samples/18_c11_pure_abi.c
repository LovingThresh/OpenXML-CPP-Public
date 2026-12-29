/* @file 18_c11_pure_abi.c */
/* Standalone v4 sample: pure C11 consumer linking only OpenXML::C. */

#include <openxml/c/openxml_abi.h>

#include <stdio.h>
#include <string.h>

static openxml_str_t ox_str(const char* text) {
    openxml_str_t s;
    s.ptr = text;
    s.byte_len = (uint32_t)strlen(text);
    return s;
}

int main(void) {
    static const char kFlatDocx[] =
        "<pkg:package xmlns:pkg=\"http://schemas.microsoft.com/office/2006/xmlPackage\">"
        "<pkg:part pkg:name=\"/_rels/.rels\" pkg:contentType=\"application/vnd.openxmlformats-package.relationships+xml\">"
        "<pkg:xmlData><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
        "</Relationships></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/word/document.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\">"
        "<pkg:xmlData><w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
        "<w:body><w:p><w:r><w:t>Hello C11</w:t></w:r></w:p><w:sectPr/></w:body></w:document>"
        "</pkg:xmlData></pkg:part></pkg:package>";

    openxml_env_t* env = NULL;
    openxml_doc_t* doc = NULL;
    openxml_blob_lease_t* zip = NULL;
    openxml_cmd_word_add_paragraph_t req;
    openxml_edit_receipt_t receipt;
    openxml_validation_report_t report;
    const void* data = NULL;
    uint64_t size = 0;

    if (openxml_env_create(NULL, &env) != OPENXML_OK) return 1;
    if (openxml_doc_open_flat(env, kFlatDocx, (uint64_t)(sizeof(kFlatDocx) - 1), 0, NULL, &doc) != OPENXML_OK) {
        (void)openxml_env_destroy(env);
        return 2;
    }

    memset(&req, 0, sizeof(req));
    req.hdr.struct_size = (uint32_t)sizeof(req);
    req.text = ox_str("Added via pure C11 ABI");
    req.present_bits[0] = UINT64_C(1) << 2;
    memset(&receipt, 0, sizeof(receipt));
    if (openxml_word_text_add_paragraph(doc, NULL, &req, &receipt, NULL) != OPENXML_OK) {
        openxml_doc_release(doc);
        (void)openxml_env_destroy(env);
        return 3;
    }

    memset(&report, 0, sizeof(report));
    if (openxml_doc_validate(doc, NULL, &report, NULL, 0, NULL) != OPENXML_OK || report.introduced != 0) {
        openxml_doc_release(doc);
        (void)openxml_env_destroy(env);
        return 4;
    }

    if (openxml_doc_save_zip(doc, &zip, NULL) != OPENXML_OK ||
        openxml_blob_data(zip, &data, &size) != OPENXML_OK || !data || size == 0) {
        if (zip) openxml_blob_release(zip);
        openxml_doc_release(doc);
        (void)openxml_env_destroy(env);
        return 5;
    }

    openxml_blob_release(zip);
    openxml_doc_release(doc);
    if (openxml_env_destroy(env) != OPENXML_OK) return 6;
    if (!openxml_can_unload()) return 7;
    printf("18_c11_pure_abi: ok (zip_bytes=%llu)\n", (unsigned long long)size);
    return 0;
}
