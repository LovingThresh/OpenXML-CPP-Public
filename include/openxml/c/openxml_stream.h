#ifndef OPENXML_STREAM_H
#define OPENXML_STREAM_H
#include <openxml/c/openxml_abi.h>
#include <string.h>

/* Bounded-memory O(1) streaming Excel (.xlsx) reader and writer helpers.
 * Pure C11 header. Distinguishes clean EOF, cancellation, resource/ZIP limits,
 * and archive/XML parse failures without allocating unbounded DOM trees. */

static inline void openxml_sheet_stream_writer_options_init(openxml_sheet_stream_writer_options_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

/* The reader loads and validates sharedStrings.xml on the first shared
 * string in the selected window. A load error is returned by next_row and
 * persists until release. Failure to reserve the output cell array leaves
 * the prepared row pending for retry and does not advance row/cell counts.
 * Row data is borrowed until the next next_row call or reader release. */
static inline void openxml_sheet_stream_reader_options_init(openxml_sheet_stream_reader_options_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_sheet_stream_row_init(openxml_sheet_stream_row_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_sheet_stream_stats_init(openxml_sheet_stream_stats_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_sheet_stream_writer_set_string_mode(
        openxml_sheet_stream_writer_options_t* opts, uint32_t mode) {
    if (!opts) return;
    opts->string_mode = mode;
    opts->present_bits[0] |= UINT64_C(1) << 0;
}

static inline void openxml_sheet_stream_writer_set_compression_level(
        openxml_sheet_stream_writer_options_t* opts, int32_t level) {
    if (!opts) return;
    opts->compression_level = level;
    opts->present_bits[0] |= UINT64_C(1) << 1;
}

static inline void openxml_sheet_stream_writer_set_single_column_shared(
        openxml_sheet_stream_writer_options_t* opts, uint32_t col0) {
    if (!opts) return;
    opts->string_mode = OPENXML_SHEET_STREAM_STRING_MODE_SHARED_SINGLE_COLUMN;
    opts->shared_column_col0 = col0;
    opts->present_bits[0] |= (UINT64_C(1) << 0) | (UINT64_C(1) << 2);
}

static inline void openxml_sheet_stream_writer_set_spill(
        openxml_sheet_stream_writer_options_t* opts, openxml_str_t temp_dir,
        uint64_t max_shared_string_bytes, uint64_t max_temp_bytes) {
    if (!opts) return;
    opts->string_mode = OPENXML_SHEET_STREAM_STRING_MODE_SHARED_SPILL;
    opts->present_bits[0] |= UINT64_C(1) << 0;
    if (temp_dir.ptr && temp_dir.byte_len) {
        opts->temp_dir = temp_dir;
        opts->present_bits[0] |= UINT64_C(1) << 3;
    }
    if (max_shared_string_bytes) {
        opts->max_shared_string_bytes = max_shared_string_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 6;
    }
    if (max_temp_bytes) {
        opts->max_temp_bytes = max_temp_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 8;
    }
}

static inline void openxml_sheet_stream_writer_set_limits(
        openxml_sheet_stream_writer_options_t* opts, uint64_t max_zip_bytes,
        uint64_t max_part_bytes, uint64_t max_row_bytes, uint32_t max_cells_per_row) {
    if (!opts) return;
    if (max_zip_bytes) {
        opts->max_zip_bytes = max_zip_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 4;
    }
    if (max_part_bytes) {
        opts->max_part_bytes = max_part_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 5;
    }
    if (max_row_bytes) {
        opts->max_row_bytes = max_row_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 9;
    }
    if (max_cells_per_row) {
        opts->max_cells_per_row = max_cells_per_row;
        opts->present_bits[0] |= UINT64_C(1) << 10;
    }
}

static inline void openxml_sheet_stream_reader_set_sheet(
        openxml_sheet_stream_reader_options_t* opts, openxml_str_t sheet_locator) {
    if (!opts) return;
    opts->sheet_locator = sheet_locator;
    opts->present_bits[0] |= UINT64_C(1) << 0;
}

static inline void openxml_sheet_stream_reader_set_limits(
        openxml_sheet_stream_reader_options_t* opts, uint64_t max_zip_bytes,
        uint64_t max_part_bytes, uint64_t max_row_bytes, uint64_t max_shared_string_bytes) {
    if (!opts) return;
    if (max_zip_bytes) {
        opts->max_zip_bytes = max_zip_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 2;
    }
    if (max_part_bytes) {
        opts->max_part_bytes = max_part_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 3;
    }
    if (max_row_bytes) {
        opts->max_row_bytes = max_row_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 4;
    }
    if (max_shared_string_bytes) {
        opts->max_shared_string_bytes = max_shared_string_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 5;
    }
}

static inline void openxml_sheet_stream_reader_set_window(
        openxml_sheet_stream_reader_options_t* opts, uint32_t start_row0, uint32_t max_rows) {
    if (!opts) return;
    opts->start_row0 = start_row0;
    opts->present_bits[0] |= UINT64_C(1) << 8;
    if (max_rows) {
        opts->max_rows = max_rows;
        opts->present_bits[0] |= UINT64_C(1) << 9;
    }
}

/* Terminal and error-state classification helpers. */
static inline int openxml_stream_is_row(int32_t status, uint32_t step) {
    return status == OPENXML_OK && step == OPENXML_SHEET_STREAM_STEP_ROW;
}

static inline int openxml_stream_is_eof(int32_t status, uint32_t step) {
    return status == OPENXML_OK && step == OPENXML_SHEET_STREAM_STEP_EOF;
}

static inline int openxml_stream_is_cancelled(int32_t status) {
    return status == OPENXML_ERR_CANCELLED;
}

static inline int openxml_stream_is_limit_exceeded(int32_t status) {
    return status == OPENXML_ERR_SECURITY_LIMIT || status == OPENXML_ERR_BUDGET_EXCEEDED;
}

static inline int openxml_stream_is_parse_failure(int32_t status) {
    return status == OPENXML_ERR_INVALID_UTF8_OR_XML || status == OPENXML_ERR_MALFORMED_ARCHIVE;
}

/* Bounded-memory O(1) streaming PresentationML (.pptx) slide reader helpers. */
static inline void openxml_slide_reader_options_init(openxml_slide_reader_options_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_slide_stream_page_init(openxml_slide_stream_page_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_slide_reader_stats_init(openxml_slide_reader_stats_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_slide_reader_set_limits(
        openxml_slide_reader_options_t* opts, uint64_t max_zip_bytes,
        uint64_t max_slide_index_bytes, uint64_t max_relationship_bytes,
        uint64_t max_slide_bytes, uint64_t max_notes_bytes) {
    if (!opts) return;
    if (max_zip_bytes) {
        opts->max_zip_bytes = max_zip_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 0;
    }
    if (max_slide_index_bytes) {
        opts->max_slide_index_bytes = max_slide_index_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 1;
    }
    if (max_relationship_bytes) {
        opts->max_relationship_bytes = max_relationship_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 2;
    }
    if (max_slide_bytes) {
        opts->max_slide_bytes = max_slide_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 3;
    }
    if (max_notes_bytes) {
        opts->max_notes_bytes = max_notes_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 4;
    }
}

static inline void openxml_slide_reader_set_window(
        openxml_slide_reader_options_t* opts, uint32_t start_slide0, uint32_t max_slides) {
    if (!opts) return;
    opts->start_slide0 = start_slide0;
    opts->present_bits[0] |= UINT64_C(1) << 5;
    if (max_slides) {
        opts->max_slides = max_slides;
        opts->present_bits[0] |= UINT64_C(1) << 6;
    }
}

static inline void openxml_slide_reader_set_include_notes(
        openxml_slide_reader_options_t* opts, int include_notes) {
    if (!opts) return;
    opts->include_notes = include_notes ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
    opts->present_bits[0] |= UINT64_C(1) << 7;
}

static inline int openxml_stream_is_slide(int32_t status, uint32_t step) {
    return status == OPENXML_OK && step == OPENXML_SLIDE_STREAM_STEP_SLIDE;
}

static inline int openxml_stream_is_slide_eof(int32_t status, uint32_t step) {
    return status == OPENXML_OK && step == OPENXML_SLIDE_STREAM_STEP_EOF;
}

/* Bounded-memory O(1) streaming WordprocessingML (.docx) story reader helpers. */
static inline void openxml_word_story_reader_options_init(openxml_word_story_reader_options_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_word_story_paragraph_init(openxml_word_story_paragraph_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_word_story_reader_stats_init(openxml_word_story_reader_stats_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_word_story_reader_set_scope(
        openxml_word_story_reader_options_t* opts, uint32_t scope, uint32_t part_index) {
    if (!opts) return;
    opts->scope = scope;
    opts->part_index = part_index;
    opts->present_bits[0] |= (UINT64_C(1) << 7) | (UINT64_C(1) << 8);
}

static inline void openxml_word_story_reader_set_part_uri(
        openxml_word_story_reader_options_t* opts, openxml_str_t part_uri) {
    if (!opts) return;
    opts->part_uri = part_uri;
    opts->present_bits[0] |= UINT64_C(1) << 0;
}

static inline void openxml_word_story_reader_set_window(
        openxml_word_story_reader_options_t* opts, uint64_t offset, uint32_t limit) {
    if (!opts) return;
    opts->offset = offset;
    opts->present_bits[0] |= UINT64_C(1) << 5;
    if (limit) {
        opts->limit = limit;
        opts->present_bits[0] |= UINT64_C(1) << 6;
    }
}

static inline void openxml_word_story_reader_set_limits(
        openxml_word_story_reader_options_t* opts, uint64_t max_zip_bytes,
        uint64_t max_relationship_bytes, uint64_t max_part_bytes,
        uint64_t max_paragraph_group_bytes) {
    if (!opts) return;
    if (max_zip_bytes) {
        opts->max_zip_bytes = max_zip_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 1;
    }
    if (max_relationship_bytes) {
        opts->max_relationship_bytes = max_relationship_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 2;
    }
    if (max_part_bytes) {
        opts->max_part_bytes = max_part_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 3;
    }
    if (max_paragraph_group_bytes) {
        opts->max_paragraph_group_bytes = max_paragraph_group_bytes;
        opts->present_bits[0] |= UINT64_C(1) << 4;
    }
}

static inline int openxml_stream_is_paragraph(int32_t status, uint32_t step) {
    return status == OPENXML_OK && step == OPENXML_WORD_STORY_STEP_PARAGRAPH;
}

static inline int openxml_stream_is_story_eof(int32_t status, uint32_t step) {
    return status == OPENXML_OK && step == OPENXML_WORD_STORY_STEP_EOF;
}

static inline int openxml_stream_is_story_window_end(int32_t status, uint32_t step) {
    return status == OPENXML_OK && step == OPENXML_WORD_STORY_STEP_WINDOW_END;
}

#endif
