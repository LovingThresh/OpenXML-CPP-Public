/* Pure C11 consumer exercising bounded-memory O(1) WordStoryReader across
 * custom relationship layouts, nested paragraphs, field results, deletions,
 * AlternateContent, Strict OOXML, head/deep windows, skip, tail corruption,
 * DTD/limit rejections, and a >200 MB streaming package with cancellation. */
#include <openxml/c/openxml_stream.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "word_story_reader:%d: %s\n", __LINE__, #expr); goto cleanup; } } while (0)
#define CHECK_RC(call, exp) do { int32_t _rc = (call); if (_rc != (exp)) { fprintf(stderr, "word_story_reader:%d: %s returned %d (expected %d)\n", __LINE__, #call, (int)_rc, (int)(exp)); goto cleanup; } } while (0)

#ifdef TEST_PROTOCOL
int compare_word_story_protocol(openxml_env_t* env, const char* zip_path);
#endif

static openxml_str_t cstr(const char* s) {
    openxml_str_t out = {0};
    out.ptr = s;
    out.byte_len = (uint32_t)strlen(s);
    return out;
}

static int str_eq(openxml_str_t s, const char* lit) {
    size_t n = strlen(lit);
    return s.byte_len == n && (n == 0 || (s.ptr && memcmp(s.ptr, lit, n) == 0));
}

static uint32_t crc32_update(uint32_t crc, const void* data, size_t len) {
    const unsigned char* p = (const unsigned char*)data;
    for (size_t i = 0; i < len; ++i) {
        crc ^= (uint32_t)p[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return crc;
}

static uint64_t total_env_used(const openxml_env_t* env) {
    uint64_t sum = 0;
    for (uint32_t i = 0; i < 7u; ++i) {
        uint64_t used = 0, limit = 0;
        if (openxml_env_budget(env, i, &used, &limit) == OPENXML_OK) sum += used;
    }
    return sum;
}

static void put16(unsigned char* p, uint16_t v) {
    p[0] = (unsigned char)(v & 0xFFu);
    p[1] = (unsigned char)((v >> 8) & 0xFFu);
}

static void put32(unsigned char* p, uint32_t v) {
    p[0] = (unsigned char)(v & 0xFFu);
    p[1] = (unsigned char)((v >> 8) & 0xFFu);
    p[2] = (unsigned char)((v >> 16) & 0xFFu);
    p[3] = (unsigned char)((v >> 24) & 0xFFu);
}

typedef struct zip_entry {
    const char* name;
    const char* data;
    size_t len;
} zip_entry_t;

static int write_stored_zip(const char* path, const zip_entry_t* entries, size_t count) {
    FILE* f = fopen(path, "wb");
    if (!f) return 0;
    uint32_t offsets[16];
    uint32_t crcs[16];
    if (count > 16) { fclose(f); return 0; }
    uint32_t pos = 0;
    for (size_t i = 0; i < count; ++i) {
        size_t nlen = strlen(entries[i].name);
        uint32_t crc = ~crc32_update(0xFFFFFFFFu, entries[i].data, entries[i].len);
        offsets[i] = pos;
        crcs[i] = crc;
        unsigned char lfh[30] = {0};
        put32(lfh + 0, 0x04034b50u);
        put16(lfh + 4, 20);
        put16(lfh + 6, 0x0800);
        put16(lfh + 8, 0);
        put32(lfh + 14, crc);
        put32(lfh + 18, (uint32_t)entries[i].len);
        put32(lfh + 22, (uint32_t)entries[i].len);
        put16(lfh + 26, (uint16_t)nlen);
        fwrite(lfh, 1, 30, f);
        fwrite(entries[i].name, 1, nlen, f);
        if (entries[i].len) fwrite(entries[i].data, 1, entries[i].len, f);
        pos += 30u + (uint32_t)nlen + (uint32_t)entries[i].len;
    }
    uint32_t cd_start = pos;
    for (size_t i = 0; i < count; ++i) {
        size_t nlen = strlen(entries[i].name);
        unsigned char cdh[46] = {0};
        put32(cdh + 0, 0x02014b50u);
        put16(cdh + 4, 20);
        put16(cdh + 6, 20);
        put16(cdh + 8, 0x0800);
        put16(cdh + 10, 0);
        put32(cdh + 16, crcs[i]);
        put32(cdh + 20, (uint32_t)entries[i].len);
        put32(cdh + 24, (uint32_t)entries[i].len);
        put16(cdh + 28, (uint16_t)nlen);
        put32(cdh + 42, offsets[i]);
        fwrite(cdh, 1, 46, f);
        fwrite(entries[i].name, 1, nlen, f);
        pos += 46u + (uint32_t)nlen;
    }
    unsigned char eocd[22] = {0};
    put32(eocd + 0, 0x06054b50u);
    put16(eocd + 8, (uint16_t)count);
    put16(eocd + 10, (uint16_t)count);
    put32(eocd + 12, pos - cd_start);
    put32(eocd + 16, cd_start);
    fwrite(eocd, 1, 22, f);
    int ok = fflush(f) == 0 && fclose(f) == 0;
    return ok;
}

static int write_docx_with_doc(const char* path, const char* doc_xml, size_t doc_len) {
    static const char* kRels =
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
        "</Relationships>";
    zip_entry_t entries[2];
    entries[0].name = "_rels/.rels";
    entries[0].data = kRels;
    entries[0].len = strlen(kRels);
    entries[1].name = "word/document.xml";
    entries[1].data = doc_xml;
    entries[1].len = doc_len;
    return write_stored_zip(path, entries, 2);
}

/* Streams a >205 MiB stored .docx with ~200K paragraphs in bounded memory. */
static int write_giant_docx(const char* path, uint64_t min_doc_bytes, uint64_t* out_paras, uint64_t* out_doc_bytes) {
    static const char* kRels =
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
        "</Relationships>";
    static const char* kHead =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body>";
    static const char* kTail = "</w:body></w:document>";
    static const char* kParaPrefix = "<w:p><w:r><w:t>";
    static const char* kParaSuffix = "</w:t></w:r></w:p>";
    static const char* kPayload =
        "Streaming story reader memory bound verification payload line 0123456789abcdef "
        "0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef "
        "0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef "
        "0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef "
        "0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef "
        "0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef "
        "0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef "
        "0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef "
        "0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef "
        "0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef "
        "0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef "
        "0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef 0123456789abcdef ";

    /* Build one ~1 KiB paragraph block and compute its CRC once via sequential write. */
    char para_buf[1200];
    int plen = snprintf(para_buf, sizeof(para_buf), "%s%s%s", kParaPrefix, kPayload, kParaSuffix);
    if (plen <= 0) return 0;

    FILE* f = fopen(path, "wb");
    if (!f) return 0;

    uint32_t offsets[2];
    uint32_t crcs[2];
    uint32_t sizes[2];
    const char* names[2] = {"_rels/.rels", "word/document.xml"};

    /* Entry 0: _rels/.rels */
    {
        size_t rlen = strlen(kRels);
        size_t nlen = strlen(names[0]);
        uint32_t crc = ~crc32_update(0xFFFFFFFFu, kRels, rlen);
        unsigned char lfh[30] = {0};
        offsets[0] = 0;
        crcs[0] = crc;
        sizes[0] = (uint32_t)rlen;
        put32(lfh + 0, 0x04034b50u);
        put16(lfh + 4, 20);
        put16(lfh + 6, 0x0800);
        put32(lfh + 14, crc);
        put32(lfh + 18, (uint32_t)rlen);
        put32(lfh + 22, (uint32_t)rlen);
        put16(lfh + 26, (uint16_t)nlen);
        fwrite(lfh, 1, 30, f);
        fwrite(names[0], 1, nlen, f);
        fwrite(kRels, 1, rlen, f);
    }

    /* Entry 1: word/document.xml (stored, placeholder header patched at end). */
    long doc_lfh_pos = ftell(f);
    size_t dnlen = strlen(names[1]);
    offsets[1] = (uint32_t)doc_lfh_pos;
    unsigned char doc_lfh[30] = {0};
    fwrite(doc_lfh, 1, 30, f);
    fwrite(names[1], 1, dnlen, f);

    uint32_t crc = 0xFFFFFFFFu;
    uint64_t doc_bytes = 0;
    uint64_t paras = 0;
    size_t hlen = strlen(kHead);
    fwrite(kHead, 1, hlen, f);
    crc = crc32_update(crc, kHead, hlen);
    doc_bytes += hlen;
    while (doc_bytes < min_doc_bytes) {
        fwrite(para_buf, 1, (size_t)plen, f);
        crc = crc32_update(crc, para_buf, (size_t)plen);
        doc_bytes += (uint64_t)plen;
        ++paras;
    }
    size_t tlen = strlen(kTail);
    fwrite(kTail, 1, tlen, f);
    crc = crc32_update(crc, kTail, tlen);
    doc_bytes += tlen;
    crcs[1] = ~crc;
    sizes[1] = (uint32_t)doc_bytes;

    long cd_start = ftell(f);
    uint32_t cd_pos = (uint32_t)cd_start;
    for (size_t i = 0; i < 2; ++i) {
        size_t nlen = strlen(names[i]);
        unsigned char cdh[46] = {0};
        put32(cdh + 0, 0x02014b50u);
        put16(cdh + 4, 20);
        put16(cdh + 6, 20);
        put16(cdh + 8, 0x0800);
        put32(cdh + 16, crcs[i]);
        put32(cdh + 20, sizes[i]);
        put32(cdh + 24, sizes[i]);
        put16(cdh + 28, (uint16_t)nlen);
        put32(cdh + 42, offsets[i]);
        fwrite(cdh, 1, 46, f);
        fwrite(names[i], 1, nlen, f);
        cd_pos += 46u + (uint32_t)nlen;
    }
    unsigned char eocd[22] = {0};
    put32(eocd + 0, 0x06054b50u);
    put16(eocd + 8, 2);
    put16(eocd + 10, 2);
    put32(eocd + 12, cd_pos - (uint32_t)cd_start);
    put32(eocd + 16, (uint32_t)cd_start);
    fwrite(eocd, 1, 22, f);

    /* Patch entry 1 LFH */
    fseek(f, doc_lfh_pos, SEEK_SET);
    put32(doc_lfh + 0, 0x04034b50u);
    put16(doc_lfh + 4, 20);
    put16(doc_lfh + 6, 0x0800);
    put32(doc_lfh + 14, crcs[1]);
    put32(doc_lfh + 18, sizes[1]);
    put32(doc_lfh + 22, sizes[1]);
    put16(doc_lfh + 26, (uint16_t)dnlen);
    fwrite(doc_lfh, 1, 30, f);

    int ok = fflush(f) == 0 && fclose(f) == 0;
    *out_paras = paras;
    *out_doc_bytes = doc_bytes;
    return ok;
}

int main(void) {
    int rc = 1;
    openxml_env_t* env = NULL;
    openxml_word_story_reader_t* r1 = NULL;
    openxml_word_story_reader_t* r2 = NULL;
    openxml_word_story_reader_t* r3 = NULL;
    openxml_cancel_t* cancel = NULL;
    char* big_xml = NULL;
    char* long_xml = NULL;
    char* expected_long = NULL;

    char p_custom[128], p_win[128], p_bad_tail[128], p_dtd[128], p_strict[128], p_giant[128], p_long[128];
    unsigned pid = (unsigned)getpid();
    snprintf(p_custom, sizeof(p_custom), "ox_story_custom_%u.docx", pid);
    snprintf(p_win, sizeof(p_win), "ox_story_win_%u.docx", pid);
    snprintf(p_bad_tail, sizeof(p_bad_tail), "ox_story_badtail_%u.docx", pid);
    snprintf(p_dtd, sizeof(p_dtd), "ox_story_dtd_%u.docx", pid);
    snprintf(p_strict, sizeof(p_strict), "ox_story_strict_%u.docx", pid);
    snprintf(p_giant, sizeof(p_giant), "ox_story_giant_%u.docx", pid);
    snprintf(p_long, sizeof(p_long), "ox_story_long_%u.docx", pid);

    CHECK_RC(openxml_env_create(NULL, &env), OPENXML_OK);

    /* 1. Custom URIs, relative+abs dedup, nested textbox/table, del/moveFrom, Choice/Fallback, fldSimple, notes/comments. */
    {
        static const char* kRootRels =
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"doc\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"custom/book/main.xml\"/>"
            "</Relationships>";
        static const char* kMain =
            "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\""
            " xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\""
            " xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><w:body>"
            "<w:p w14:paraId=\"0000F00D\">"
            "<w:r><w:t>A &amp; </w:t></w:r>"
            "<w:r><w:t>B</w:t><w:tab/><w:br/></w:r>"
            "<w:del><w:r><w:delText>deleted</w:delText></w:r></w:del>"
            "<w:moveFrom><w:r><w:t>moved</w:t></w:r></w:moveFrom>"
            "<mc:AlternateContent><mc:Choice Requires=\"x\"><w:r><w:t>choice</w:t></w:r></mc:Choice>"
            "<mc:Fallback><w:r><w:t>fb</w:t></w:r></mc:Fallback></mc:AlternateContent>"
            "<w:r><w:pict><w:txbxContent><w:p><w:r><w:t>box</w:t></w:r></w:p></w:txbxContent></w:pict></w:r>"
            "<w:fldSimple w:instr=\"DATE\"><w:r><w:instrText>code</w:instrText><w:t>result</w:t></w:r></w:fldSimple>"
            "</w:p>"
            "<w:tbl><w:tr><w:tc><w:p><w:r><w:t>cell</w:t></w:r></w:p></w:tc></w:tr></w:tbl>"
            "</w:body></w:document>";
        static const char* kMainRels =
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"h1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/header\" Target=\"../parts/a.xml\"/>"
            "<Relationship Id=\"h2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/header\" Target=\"/custom/parts/a.xml\"/>"
            "<Relationship Id=\"h3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/header\" Target=\"../parts/b.xml\"/>"
            "<Relationship Id=\"f1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/footer\" Target=\"../parts/ftr.xml\"/>"
            "<Relationship Id=\"n1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/footnotes\" Target=\"../parts/notes.xml\"/>"
            "<Relationship Id=\"e1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/endnotes\" Target=\"../parts/enotes.xml\"/>"
            "<Relationship Id=\"c1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/comments\" Target=\"../parts/comments.xml\"/>"
            "</Relationships>";
        static const char* kHdrA = "<hdr xmlns=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><p><r><t>Header A</t></r></p></hdr>";
        static const char* kHdrB = "<hdr xmlns=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><p><r><t>Header B</t></r></p></hdr>";
        static const char* kFtr = "<ftr xmlns=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><p><r><t>Footer 1</t></r></p></ftr>";
        static const char* kNotes = "<w:footnotes xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:footnote w:id=\"7\"><w:p><w:r><w:t>note 7</w:t></w:r></w:p></w:footnote></w:footnotes>";
        static const char* kEnotes = "<w:endnotes xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:endnote w:id=\"9\"><w:p><w:r><w:t>endnote 9</w:t></w:r></w:p></w:endnote></w:endnotes>";
        static const char* kComments = "<w:comments xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:comment w:id=\"42\"><w:p><w:r><w:t>comment 42</w:t></w:r></w:p></w:comment></w:comments>";
        static const char* kTypes =
            "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
            "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
            "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
            "<Override PartName=\"/custom/book/main.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
            "<Override PartName=\"/custom/parts/a.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml\"/>"
            "<Override PartName=\"/custom/parts/b.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml\"/>"
            "<Override PartName=\"/custom/parts/ftr.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml\"/>"
            "<Override PartName=\"/custom/parts/notes.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.footnotes+xml\"/>"
            "<Override PartName=\"/custom/parts/enotes.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.endnotes+xml\"/>"
            "<Override PartName=\"/custom/parts/comments.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.comments+xml\"/>"
            "</Types>";
        zip_entry_t entries[] = {
            {"[Content_Types].xml", kTypes, strlen(kTypes)},
            {"_rels/.rels", kRootRels, strlen(kRootRels)},
            {"custom/book/main.xml", kMain, strlen(kMain)},
            {"custom/book/_rels/main.xml.rels", kMainRels, strlen(kMainRels)},
            {"custom/parts/a.xml", kHdrA, strlen(kHdrA)},
            {"custom/parts/b.xml", kHdrB, strlen(kHdrB)},
            {"custom/parts/ftr.xml", kFtr, strlen(kFtr)},
            {"custom/parts/notes.xml", kNotes, strlen(kNotes)},
            {"custom/parts/enotes.xml", kEnotes, strlen(kEnotes)},
            {"custom/parts/comments.xml", kComments, strlen(kComments)},
        };
        CHECK(write_stored_zip(p_custom, entries, sizeof(entries) / sizeof(entries[0])));

        openxml_str_t path = cstr(p_custom);
        openxml_word_story_reader_options_t o1, o2, o3;
        openxml_word_story_reader_options_init(&o1);
        openxml_word_story_reader_options_init(&o2);
        openxml_word_story_reader_options_init(&o3);
        openxml_word_story_reader_set_scope(&o1, OPENXML_WORD_STORY_SCOPE_BODY, 0);
        openxml_word_story_reader_set_scope(&o2, OPENXML_WORD_STORY_SCOPE_HEADER, 1);
        openxml_word_story_reader_set_scope(&o3, OPENXML_WORD_STORY_SCOPE_FOOTNOTE, 0);

        /* Interleaved open across Body + Header[1] + Footnote[0]. */
        CHECK_RC(openxml_word_story_reader_open(env, &path, &o1, NULL, &r1), OPENXML_OK);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &o2, NULL, &r2), OPENXML_OK);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &o3, NULL, &r3), OPENXML_OK);

        openxml_word_story_paragraph_t para;
        uint32_t step = 0;
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(openxml_stream_is_paragraph(OPENXML_OK, step));
        CHECK(str_eq(para.part_uri, "custom/book/main.xml"));
        CHECK(str_eq(para.paragraph_id, "0000F00D"));
        CHECK(str_eq(para.text, "A & B\t\nfbresult"));
        CHECK(para.ordinal == 0 && para.table_depth == 0 && para.textbox_depth == 0);

        /* Interleave header read */
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r2, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH);
        CHECK(str_eq(para.part_uri, "custom/parts/b.xml"));
        CHECK(str_eq(para.text, "Header B"));
        openxml_word_story_reader_release(r2);
        r2 = NULL;

        /* Interleave footnote read */
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r3, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH);
        CHECK(str_eq(para.record_id, "7") && str_eq(para.text, "note 7"));
        openxml_word_story_reader_release(r3);
        r3 = NULL;

        /* Continue body: nested textbox then table cell then EOF */
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH);
        CHECK(str_eq(para.text, "box") && para.ordinal == 1 && para.textbox_depth == 1);

        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH);
        CHECK(str_eq(para.text, "cell") && para.ordinal == 2 && para.table_depth == 1);

        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(openxml_stream_is_story_eof(OPENXML_OK, step));
        openxml_word_story_reader_release(r1);
        r1 = NULL;

        /* Footer / Endnote / Comment */
        openxml_word_story_reader_set_scope(&o2, OPENXML_WORD_STORY_SCOPE_FOOTER, 0);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &o2, NULL, &r2), OPENXML_OK);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r2, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH && str_eq(para.text, "Footer 1"));
        openxml_word_story_reader_release(r2); r2 = NULL;

        openxml_word_story_reader_set_scope(&o2, OPENXML_WORD_STORY_SCOPE_ENDNOTE, 0);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &o2, NULL, &r2), OPENXML_OK);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r2, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH && str_eq(para.record_id, "9") && str_eq(para.text, "endnote 9"));
        openxml_word_story_reader_release(r2); r2 = NULL;

        openxml_word_story_reader_set_scope(&o2, OPENXML_WORD_STORY_SCOPE_COMMENT, 0);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &o2, NULL, &r2), OPENXML_OK);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r2, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH && str_eq(para.record_id, "42") && str_eq(para.text, "comment 42"));
        openxml_word_story_reader_release(r2); r2 = NULL;

        /* Skip test including nested textbox paragraph inside skipped outer paragraph */
        openxml_word_story_reader_set_scope(&o1, OPENXML_WORD_STORY_SCOPE_BODY, 0);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &o1, NULL, &r1), OPENXML_OK);
        uint64_t skipped = 0;
        CHECK_RC(openxml_word_story_reader_skip(r1, 1, &skipped, NULL), OPENXML_OK);
        CHECK(skipped == 1);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH && str_eq(para.text, "box") && para.ordinal == 1);
        CHECK_RC(openxml_word_story_reader_skip(r1, 10, &skipped, NULL), OPENXML_OK);
        CHECK(skipped == 1);
        openxml_word_story_reader_release(r1); r1 = NULL;

        /* Out-of-range index & invalid scope */
        openxml_word_story_reader_set_scope(&o2, OPENXML_WORD_STORY_SCOPE_BODY, 1);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &o2, NULL, &r2), OPENXML_ERR_STALE_LOCATOR);
        openxml_word_story_reader_set_scope(&o2, OPENXML_WORD_STORY_SCOPE_HEADER, 99);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &o2, NULL, &r2), OPENXML_ERR_STALE_LOCATOR);
        openxml_word_story_reader_set_scope(&o2, 99, 0);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &o2, NULL, &r2), OPENXML_ERR_INVALID_ARGUMENT);

        CHECK(total_env_used(env) == 0);
    }

    /* 2. Head & deep windows on 30,000 paragraphs prove lazy decompression. */
    {
        size_t cap = 30000u * 72u + 256u;
        big_xml = (char*)malloc(cap);
        CHECK(big_xml != NULL);
        size_t len = (size_t)snprintf(big_xml, cap,
            "<document xmlns=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><body>");
        for (int i = 0; i < 30000; ++i) {
            len += (size_t)snprintf(big_xml + len, cap - len,
                "<p><r><t>Article %d describes an agreement.</t></r></p>", i);
        }
        len += (size_t)snprintf(big_xml + len, cap - len, "</body></document>");
        CHECK(write_docx_with_doc(p_win, big_xml, len));
        free(big_xml); big_xml = NULL;

        openxml_str_t path = cstr(p_win);
        openxml_word_story_reader_options_t opt;
        openxml_word_story_reader_stats_t s_head, s_deep;
        openxml_word_story_paragraph_t para;
        uint32_t step = 0;

        openxml_word_story_reader_options_init(&opt);
        openxml_word_story_reader_set_window(&opt, 0, 2);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &opt, NULL, &r1), OPENXML_OK);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH && para.ordinal == 0);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH && para.ordinal == 1);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(openxml_stream_is_story_window_end(OPENXML_OK, step));
        openxml_word_story_reader_stats_init(&s_head);
        CHECK_RC(openxml_word_story_reader_stats(r1, &s_head), OPENXML_OK);
        CHECK(s_head.inflated_bytes > 0 && s_head.inflated_bytes < s_head.declared_bytes);
        openxml_word_story_reader_release(r1); r1 = NULL;

        openxml_word_story_reader_options_init(&opt);
        openxml_word_story_reader_set_window(&opt, 20000, 2);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &opt, NULL, &r1), OPENXML_OK);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH && para.ordinal == 20000);
        CHECK(str_eq(para.text, "Article 20000 describes an agreement."));
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH && para.ordinal == 20001);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(openxml_stream_is_story_window_end(OPENXML_OK, step));
        openxml_word_story_reader_stats_init(&s_deep);
        CHECK_RC(openxml_word_story_reader_stats(r1, &s_deep), OPENXML_OK);
        CHECK(s_deep.inflated_bytes > s_head.inflated_bytes && s_deep.inflated_bytes < s_deep.declared_bytes);
        openxml_word_story_reader_release(r1); r1 = NULL;
    }

    /* 3. Tail corruption hidden by window end, caught on full read (sticky error), and group budget limit. */
    {
        static const char* kBadTail =
            "<document xmlns=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
            "<body><p><r><t>Text</t></r></p></bad>";
        CHECK(write_docx_with_doc(p_bad_tail, kBadTail, strlen(kBadTail)));
        openxml_str_t path = cstr(p_bad_tail);
        openxml_word_story_reader_options_t opt;
        openxml_word_story_paragraph_t para;
        uint32_t step = 0;

        openxml_word_story_reader_options_init(&opt);
        openxml_word_story_reader_set_window(&opt, 0, 1);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &opt, NULL, &r1), OPENXML_OK);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH && str_eq(para.text, "Text"));
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_WINDOW_END);
        openxml_word_story_reader_release(r1); r1 = NULL;

        openxml_word_story_reader_options_init(&opt);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &opt, NULL, &r1), OPENXML_OK);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH);
        openxml_word_story_paragraph_init(&para);
        int32_t tail_rc = openxml_word_story_reader_next(r1, &step, &para, NULL);
        CHECK(tail_rc == OPENXML_ERR_INVALID_UTF8_OR_XML);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), tail_rc);
        openxml_word_story_reader_release(r1); r1 = NULL;

        openxml_word_story_reader_options_init(&opt);
        openxml_word_story_reader_set_limits(&opt, 0, 0, 0, 32);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &opt, NULL, &r1), OPENXML_OK);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_ERR_SECURITY_LIMIT);
        openxml_word_story_reader_release(r1); r1 = NULL;
    }

    /* 4. Reject DTD / XXE with OPENXML_ERR_SECURITY_LIMIT. */
    {
        static const char* kDtd =
            "<?xml version=\"1.0\"?><!DOCTYPE document [<!ENTITY x \"boom\">]>"
            "<document xmlns=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
            "<body><p><r><t>&x;</t></r></p></body></document>";
        CHECK(write_docx_with_doc(p_dtd, kDtd, strlen(kDtd)));
        openxml_str_t path = cstr(p_dtd);
        CHECK_RC(openxml_word_story_reader_open(env, &path, NULL, NULL, &r1), OPENXML_OK);
        openxml_word_story_paragraph_t para;
        uint32_t step = 0;
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_ERR_SECURITY_LIMIT);
        openxml_word_story_reader_release(r1); r1 = NULL;
    }

    /* 5. Strict OOXML namespace projection. */
    {
        static const char* kStrictRels =
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"rId1\" Type=\"http://purl.oclc.org/ooxml/officeDocument/relationships/officeDocument\" Target=\"word/document.xml\"/>"
            "</Relationships>";
        static const char* kStrictDoc =
            "<w:document xmlns:w=\"http://purl.oclc.org/ooxml/wordprocessingml/main\"><w:body>"
            "<w:p><w:r><w:t>Strict story</w:t><w:cr/></w:r><w:r><w:t>Line 2</w:t></w:r></w:p>"
            "</w:body></w:document>";
        zip_entry_t entries[] = {
            {"_rels/.rels", kStrictRels, strlen(kStrictRels)},
            {"word/document.xml", kStrictDoc, strlen(kStrictDoc)},
        };
        CHECK(write_stored_zip(p_strict, entries, 2));
        openxml_str_t path = cstr(p_strict);
        CHECK_RC(openxml_word_story_reader_open(env, &path, NULL, NULL, &r1), OPENXML_OK);
        openxml_word_story_paragraph_t para;
        uint32_t step = 0;
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH && str_eq(para.text, "Strict story\nLine 2"));
        openxml_word_story_reader_release(r1); r1 = NULL;
    }

    /* 6. >200 MiB giant .docx streaming memory bound (<32 MiB) & mid-stream cancellation. */
    {
        uint64_t expected_paras = 0, doc_bytes = 0;
        const uint64_t kMinGiantBytes = 205ULL * 1024ULL * 1024ULL;
        CHECK(write_giant_docx(p_giant, kMinGiantBytes, &expected_paras, &doc_bytes));
        CHECK(doc_bytes >= kMinGiantBytes);

        openxml_str_t path = cstr(p_giant);
        CHECK_RC(openxml_word_story_reader_open(env, &path, NULL, NULL, &r1), OPENXML_OK);
        uint64_t read_count = 0, peak_env = 0;
        openxml_word_story_paragraph_t para;
        uint32_t step = 0;
        for (;;) {
            openxml_word_story_paragraph_init(&para);
            CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
            if (step == OPENXML_WORD_STORY_STEP_EOF) break;
            CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH);
            if ((read_count & 4095u) == 0) {
                uint64_t used = total_env_used(env);
                if (used > peak_env) peak_env = used;
            }
            ++read_count;
        }
        openxml_word_story_reader_stats_t st;
        openxml_word_story_reader_stats_init(&st);
        CHECK_RC(openxml_word_story_reader_stats(r1, &st), OPENXML_OK);
        const uint64_t kMaxMem = 32ULL * 1024ULL * 1024ULL;
        fprintf(stdout, "giant_docx: doc_bytes=%llu paras=%llu peak_env=%llu peak_parser=%llu\n",
                (unsigned long long)st.declared_bytes, (unsigned long long)read_count,
                (unsigned long long)peak_env, (unsigned long long)st.peak_parser_bytes);
        CHECK(read_count == expected_paras);
        CHECK(st.declared_bytes >= kMinGiantBytes);
        CHECK(peak_env < kMaxMem);
        CHECK(st.peak_parser_bytes < kMaxMem);
        openxml_word_story_reader_release(r1); r1 = NULL;
        CHECK(total_env_used(env) == 0);

        /* Mid-stream cancellation on >200 MiB package. */
        CHECK_RC(openxml_cancel_create(env, &cancel), OPENXML_OK);
        CHECK_RC(openxml_word_story_reader_open(env, &path, NULL, cancel, &r1), OPENXML_OK);
        int32_t cancel_rc = OPENXML_OK;
        for (int i = 0; i < 100; ++i) {
            if (i == 5) CHECK_RC(openxml_cancel_request(cancel), OPENXML_OK);
            openxml_word_story_paragraph_init(&para);
            cancel_rc = openxml_word_story_reader_next(r1, &step, &para, cancel);
            if (cancel_rc != OPENXML_OK) break;
        }
        CHECK(cancel_rc == OPENXML_ERR_CANCELLED);
        openxml_word_story_reader_stats_init(&st);
        CHECK_RC(openxml_word_story_reader_stats(r1, &st), OPENXML_OK);
        CHECK(st.inflated_bytes < st.declared_bytes / 10u);
        openxml_word_story_reader_release(r1); r1 = NULL;
        openxml_cancel_release(cancel); cancel = NULL;
        CHECK(total_env_used(env) == 0);
    }

    /* 7. >100 KiB multi-chunk single paragraph (CJK + entities + tab/br) and 64 KiB budget limit. */
    {
        static const char* kSegXmlPrefix = "<w:r><w:t xml:space=\"preserve\">";
        static const char* kSegXmlSuffix = "</w:t><w:tab/><w:br/></w:r>";
        static const char* kSegRawHead = "中文长段跨块校验 & < > ";
        static const char* kSegXmlHead = "中文长段跨块校验 &amp; &lt; &gt; ";
        static const char* kPad =
            "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
            "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
        const int kSegs = 160;
        const size_t xml_cap = (size_t)kSegs * 1200u + 512u;
        const size_t exp_cap = (size_t)kSegs * 1100u + 64u;
        long_xml = (char*)malloc(xml_cap);
        expected_long = (char*)malloc(exp_cap);
        CHECK(long_xml != NULL && expected_long != NULL);

        size_t xlen = (size_t)snprintf(long_xml, xml_cap,
            "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\""
            " xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\"><w:body>"
            "<w:p w14:paraId=\"BEEF1234\">");
        size_t elen = 0;
        for (int i = 0; i < kSegs; ++i) {
            int n = snprintf(long_xml + xlen, xml_cap - xlen,
                "%s[%03d]%s%s%s%s%s%s%s%s%s%s",
                kSegXmlPrefix, i, kSegXmlHead,
                kPad, kPad, kPad, kPad, kPad, kPad, kPad, kPad,
                kSegXmlSuffix);
            CHECK(n > 0 && xlen + (size_t)n < xml_cap);
            xlen += (size_t)n;

            int m = snprintf(expected_long + elen, exp_cap - elen,
                "[%03d]%s%s%s%s%s%s%s%s%s\t\n",
                i, kSegRawHead,
                kPad, kPad, kPad, kPad, kPad, kPad, kPad, kPad);
            CHECK(m > 0 && elen + (size_t)m < exp_cap);
            elen += (size_t)m;
        }
        xlen += (size_t)snprintf(long_xml + xlen, xml_cap - xlen,
            "</w:p><w:p><w:r><w:t>Tail paragraph after long block</w:t></w:r></w:p></w:body></w:document>");
        CHECK(elen > 160u * 1024u);
        CHECK(write_docx_with_doc(p_long, long_xml, xlen));
        free(long_xml); long_xml = NULL;

        openxml_str_t path = cstr(p_long);
        CHECK_RC(openxml_word_story_reader_open(env, &path, NULL, NULL, &r1), OPENXML_OK);
        openxml_word_story_paragraph_t para;
        uint32_t step = 0;
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH && para.ordinal == 0);
        CHECK(str_eq(para.paragraph_id, "BEEF1234"));
        CHECK(para.text.byte_len == elen);
        CHECK(memcmp(para.text.ptr, expected_long, elen) == 0);

        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_PARAGRAPH && para.ordinal == 1);
        CHECK(str_eq(para.text, "Tail paragraph after long block"));

        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_OK);
        CHECK(step == OPENXML_WORD_STORY_STEP_EOF);
        openxml_word_story_reader_release(r1); r1 = NULL;
        CHECK(total_env_used(env) == 0);
        free(expected_long); expected_long = NULL;

        /* Re-open with 64 KiB paragraph group cap -> sticky OPENXML_ERR_SECURITY_LIMIT. */
        openxml_word_story_reader_options_t opt;
        openxml_word_story_reader_options_init(&opt);
        openxml_word_story_reader_set_limits(&opt, 0, 0, 0, 64u * 1024u);
        CHECK_RC(openxml_word_story_reader_open(env, &path, &opt, NULL, &r1), OPENXML_OK);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_ERR_SECURITY_LIMIT);
        openxml_word_story_paragraph_init(&para);
        CHECK_RC(openxml_word_story_reader_next(r1, &step, &para, NULL), OPENXML_ERR_SECURITY_LIMIT);
        openxml_word_story_reader_release(r1); r1 = NULL;
        CHECK(total_env_used(env) == 0);
        fprintf(stdout, "long_paragraph: bytes=%zu (>160 KiB) OK, 64 KiB cap rejected OK\n", elen);
    }

#ifdef TEST_PROTOCOL
    CHECK(!compare_word_story_protocol(env, p_custom));
#endif

    rc = 0;
cleanup:
    if (big_xml) free(big_xml);
    if (long_xml) free(long_xml);
    if (expected_long) free(expected_long);
    if (r1) openxml_word_story_reader_release(r1);
    if (r2) openxml_word_story_reader_release(r2);
    if (r3) openxml_word_story_reader_release(r3);
    if (cancel) openxml_cancel_release(cancel);
    if (env) (void)openxml_env_destroy(env);
    remove(p_custom);
    remove(p_win);
    remove(p_bad_tail);
    remove(p_dtd);
    remove(p_strict);
    remove(p_giant);
    remove(p_long);
    return rc;
}
