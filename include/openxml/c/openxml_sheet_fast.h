#ifndef OPENXML_SHEET_FAST_H
#define OPENXML_SHEET_FAST_H
#include <openxml/c/openxml_abi.h>
#include <string.h>

/* Zero-based coordinates. Single-cell A1 anchors never fall back to A1 on
 * parse failure. The caller keeps its existing request unchanged on error. */
static inline int32_t openxml_sheet_matrix_anchor(openxml_sheet_matrix_write_req_t* req, openxml_str_t anchor) {
    uint32_t i = 0, col = 0, row = 0;
    if (!req || !anchor.ptr || anchor.reserved || !anchor.byte_len || anchor.byte_len > 10)
        return OPENXML_ERR_INVALID_ARGUMENT;
    while (i < anchor.byte_len) {
        int ch = anchor.ptr[i];
        if (ch >= 'a' && ch <= 'z') ch -= 'a' - 'A';
        if (ch < 'A' || ch > 'Z') break;
        col = col * 26 + (uint32_t)(ch - 'A' + 1);
        if (col > 16384) return OPENXML_ERR_INVALID_ARGUMENT;
        ++i;
    }
    if (!col || i == anchor.byte_len || anchor.ptr[i] == '0') return OPENXML_ERR_INVALID_ARGUMENT;
    for (; i < anchor.byte_len; ++i) {
        int ch = anchor.ptr[i];
        if (ch < '0' || ch > '9') return OPENXML_ERR_INVALID_ARGUMENT;
        row = row * 10 + (uint32_t)(ch - '0');
        if (row > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    req->start_row0 = row - 1;
    req->start_col0 = col - 1;
    return OPENXML_OK;
}

static inline int32_t openxml_sheet_write_matrix(openxml_doc_t* doc, openxml_tx_t* tx,
        const openxml_sheet_matrix_write_req_t* req, openxml_matrix_write_receipt_t* receipt,
        openxml_error_t** error, const openxml_cancel_t* cancel) {
    return openxml_cmd_exec_cancelable(doc, tx, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, req, receipt, error, cancel);
}

static inline uint32_t openxml_sheet_format_cell(char* dst, uint32_t row0, uint32_t col0) {
    char reverse[10];
    uint32_t n = 0, i = 0;
    for (++col0; col0; col0 /= 26) reverse[n++] = (char)('A' + --col0 % 26);
    while (n) dst[i++] = reverse[--n];
    for (++row0; row0; row0 /= 10) reverse[n++] = (char)('0' + row0 % 10);
    while (n) dst[i++] = reverse[--n];
    return i;
}

/* The returned ResultView owns a row-major array of arrays under "rows".
 * Release the result after consuming its nodes and UTF-8 pool. */
static inline int32_t openxml_sheet_read_matrix(const openxml_view_t* view, openxml_str_t sheet,
        uint32_t row0, uint32_t col0, uint32_t rows, uint32_t cols,
        openxml_result_t** out, openxml_error_t** error) {
    openxml_cmd_sheet_read_range_t req;
    char ref[21];
    uint32_t len;
    if (error) *error = NULL;
    if (out) *out = NULL;
    if (!rows || !cols || rows > 1048576 || cols > 16384 ||
        row0 > 1048576 - rows || col0 > 16384 - cols) return OPENXML_ERR_INVALID_ARGUMENT;
    len = openxml_sheet_format_cell(ref, row0, col0);
    ref[len++] = ':';
    len += openxml_sheet_format_cell(ref + len, row0 + rows - 1, col0 + cols - 1);
    memset(&req, 0, sizeof(req));
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = 1;
    req.sheet_locator = sheet;
    req.range.ptr = ref;
    req.range.byte_len = len;
    return openxml_sheet_cells_read_range(view, &req, out, error);
}
#endif
