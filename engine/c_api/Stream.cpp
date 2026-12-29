#include "Handles.hpp"

#include <mutex>

struct openxml_sheet_stream_writer_t {
    ox::Environment& env;
    mutable std::mutex gate;
#if OPENXML_ENABLE_SHEET
    ox::SheetStreamWriterCursor cursor;
    ox::Vec<ox::Cell> row_scratch;
    explicit openxml_sheet_stream_writer_t(ox::Environment& e) noexcept
        : env(e), row_scratch(e.memory, ox::Budget::staging) {}
#else
    explicit openxml_sheet_stream_writer_t(ox::Environment& e) noexcept : env(e) {}
#endif
};

struct openxml_sheet_stream_reader_t {
    ox::Environment& env;
    mutable std::mutex gate;
#if OPENXML_ENABLE_SHEET
    ox::SheetStreamReaderCursor cursor;
    ox::Vec<openxml_sheet_stream_cell_t> c_cells;
    explicit openxml_sheet_stream_reader_t(ox::Environment& e) noexcept
        : env(e), c_cells(e.memory, ox::Budget::staging) {}
#else
    explicit openxml_sheet_stream_reader_t(ox::Environment& e) noexcept : env(e) {}
#endif
};

struct openxml_slide_reader_t {
    ox::Environment& env;
    mutable std::mutex gate;
#if OPENXML_ENABLE_DECK
    ox::SlideReaderCursor cursor;
    ox::Vec<openxml_slide_stream_shape_t> c_shapes;
    ox::Vec<openxml_str_t> c_paragraphs;
    explicit openxml_slide_reader_t(ox::Environment& e) noexcept
        : env(e), c_shapes(e.memory, ox::Budget::staging), c_paragraphs(e.memory, ox::Budget::staging) {}
#else
    explicit openxml_slide_reader_t(ox::Environment& e) noexcept : env(e) {}
#endif
};

struct openxml_word_story_reader_t {
    ox::Environment& env;
    mutable std::mutex gate;
#if OPENXML_ENABLE_WORD
    ox::WordStoryReaderCursor cursor;
#endif
    explicit openxml_word_story_reader_t(ox::Environment& e) noexcept : env(e) {}
};

namespace {

using namespace ox;
using namespace ox::abi;

Text str_view(openxml_str_t s) noexcept {
    return (s.ptr && s.byte_len) ? Text(s.ptr, s.byte_len) : Text{};
}

int validate_optional_str(openxml_str_t s) noexcept {
    if (!ptr_pad_zero(s) || s.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (s.byte_len && !s.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}

#if OPENXML_ENABLE_SHEET
int validate_stats_output(const openxml_sheet_stream_stats_t* out, uint32_t& caller_size) noexcept {
    if (!out) return OPENXML_OK;
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    constexpr size_t min_size = offsetof(openxml_sheet_stream_stats_t, present_bits) + sizeof(out->present_bits);
    caller_size = out->hdr.struct_size;
    if (caller_size < min_size || out->hdr.flags || out->hdr.abi_minor > OPENXML_ABI_MINOR) {
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    }
    if (has_unknown_bits(out->present_bits, (UINT64_C(1) << 9) - 1u)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    return OPENXML_OK;
}

void fill_stats(const SheetStreamCursorStats& src, openxml_sheet_stream_stats_t* out, uint32_t caller_size) noexcept {
    openxml_sheet_stream_stats_t full{};
    full.hdr.struct_size = std::min<uint32_t>(caller_size, static_cast<uint32_t>(sizeof(full)));
    full.hdr.abi_minor = OPENXML_ABI_MINOR;
    if (caller_size >= offsetof(openxml_sheet_stream_stats_t, rows_processed) + sizeof(full.rows_processed)) {
        full.rows_processed = src.rows_processed;
        full.present_bits[0] |= UINT64_C(1) << 0;
    }
    if (caller_size >= offsetof(openxml_sheet_stream_stats_t, cells_processed) + sizeof(full.cells_processed)) {
        full.cells_processed = src.cells_processed;
        full.present_bits[0] |= UINT64_C(1) << 1;
    }
    if (caller_size >= offsetof(openxml_sheet_stream_stats_t, zip_bytes) + sizeof(full.zip_bytes)) {
        full.zip_bytes = src.zip_bytes;
        full.present_bits[0] |= UINT64_C(1) << 2;
    }
    if (caller_size >= offsetof(openxml_sheet_stream_stats_t, uncompressed_bytes) + sizeof(full.uncompressed_bytes)) {
        full.uncompressed_bytes = src.uncompressed_bytes;
        full.present_bits[0] |= UINT64_C(1) << 3;
    }
    if (caller_size >= offsetof(openxml_sheet_stream_stats_t, shared_string_count) + sizeof(full.shared_string_count)) {
        full.shared_string_count = src.shared_string_count;
        full.present_bits[0] |= UINT64_C(1) << 4;
    }
    if (caller_size >= offsetof(openxml_sheet_stream_stats_t, shared_string_bytes) + sizeof(full.shared_string_bytes)) {
        full.shared_string_bytes = src.shared_string_bytes;
        full.present_bits[0] |= UINT64_C(1) << 5;
    }
    if (caller_size >= offsetof(openxml_sheet_stream_stats_t, temp_spill_bytes) + sizeof(full.temp_spill_bytes)) {
        full.temp_spill_bytes = src.temp_spill_bytes;
        full.present_bits[0] |= UINT64_C(1) << 6;
    }
    if (caller_size >= offsetof(openxml_sheet_stream_stats_t, sheet_count) + sizeof(full.sheet_count)) {
        full.sheet_count = src.sheet_count;
        full.present_bits[0] |= UINT64_C(1) << 7;
    }
    if (caller_size >= offsetof(openxml_sheet_stream_stats_t, spilled_to_disk) + sizeof(full.spilled_to_disk)) {
        full.spilled_to_disk = src.spilled_to_disk ? 1u : 0u;
        full.present_bits[0] |= UINT64_C(1) << 8;
    }
    write_extensible_output(out, caller_size, full);
}
#endif

} // namespace

extern "C" {

int32_t openxml_sheet_stream_writer_create(
        openxml_env_t* env_handle, const openxml_str_t* path,
        const openxml_sheet_stream_writer_options_t* options,
        const openxml_cancel_t* cancel_handle,
        openxml_sheet_stream_writer_t** out) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (!path || !aligned(path)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int rc = validate_text(*path); rc != OPENXML_OK) return rc;
    if (!path->byte_len) return OPENXML_ERR_INVALID_ARGUMENT;

    Pin<openxml_env_t> env(env_handle);
    if (!env) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, *env);
    if (int rc = cancel.check(); rc != OPENXML_OK) return rc;

#if !OPENXML_ENABLE_SHEET
    (void)options;
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    SheetStreamWriterConfig cfg{};
    if (options) {
        openxml_sheet_stream_writer_options_t opts{};
        if (int rc = copy_input_prefix(options, opts)) return rc;
        if (opts.reserved_flags || opts.reserved_tail) return OPENXML_ERR_INVALID_ARGUMENT;

        if (opts.present_bits[0] & (UINT64_C(1) << 0)) {
            if (opts.string_mode > OPENXML_SHEET_STREAM_STRING_MODE_SHARED_SPILL) {
                return OPENXML_ERR_INVALID_ARGUMENT;
            }
            cfg.string_mode = opts.string_mode;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 1)) {
            if (opts.compression_level < -1 || opts.compression_level > 9) {
                return OPENXML_ERR_INVALID_ARGUMENT;
            }
            cfg.compression_level = opts.compression_level;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 2)) {
            if (opts.shared_column_col0 > 16383u) return OPENXML_ERR_INVALID_ARGUMENT;
            cfg.shared_column_col0 = opts.shared_column_col0;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 3)) {
            if (int rc = validate_optional_str(opts.temp_dir); rc != OPENXML_OK) return rc;
            cfg.temp_dir = str_view(opts.temp_dir);
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 4)) {
            cfg.max_zip_bytes = opts.max_zip_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 5)) {
            cfg.max_part_bytes = opts.max_part_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 6)) {
            cfg.max_shared_string_bytes = opts.max_shared_string_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 7)) {
            cfg.max_shared_string_count = opts.max_shared_string_count;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 8)) {
            cfg.max_temp_bytes = opts.max_temp_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 9)) {
            cfg.max_row_bytes = opts.max_row_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 10)) {
            if (opts.max_cells_per_row == 0 || opts.max_cells_per_row > 16384u) {
                return OPENXML_ERR_INVALID_ARGUMENT;
            }
            cfg.max_cells_per_row = opts.max_cells_per_row;
        }
    }

    return acquire_initialized<openxml_sheet_stream_writer_t>(
        *env, Budget::staging, out,
        [&](openxml_sheet_stream_writer_t& w) noexcept {
            return status(w.cursor.open(*env, str_view(*path), cfg, cancel.get()));
        },
        *env);
#endif
}

int32_t openxml_sheet_stream_writer_begin_sheet(
        openxml_sheet_stream_writer_t* writer_handle, const openxml_str_t* name,
        const openxml_cancel_t* cancel_handle) {
    if (!name || !aligned(name)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int rc = validate_text(*name); rc != OPENXML_OK) return rc;
    Pin<openxml_sheet_stream_writer_t> w(writer_handle);
    if (!w) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, w->env);
    if (int rc = cancel.check(); rc != OPENXML_OK) {
#if OPENXML_ENABLE_SHEET
        if (rc == OPENXML_ERR_CANCELLED) {
            std::lock_guard lock(w->gate);
            w->cursor.abort();
        }
#endif
        return rc;
    }
#if !OPENXML_ENABLE_SHEET
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(w->gate);
    return status(w->cursor.begin_sheet(str_view(*name), cancel.get()));
#endif
}

int32_t openxml_sheet_stream_writer_write_row(
        openxml_sheet_stream_writer_t* writer_handle, const openxml_cell_value_t* cells,
        uint32_t cell_count, const openxml_cancel_t* cancel_handle) {
    if (cell_count && (!cells || !aligned(cells))) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin<openxml_sheet_stream_writer_t> w(writer_handle);
    if (!w) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, w->env);
    if (int rc = cancel.check(); rc != OPENXML_OK) {
#if OPENXML_ENABLE_SHEET
        if (rc == OPENXML_ERR_CANCELLED) {
            std::lock_guard lock(w->gate);
            w->cursor.abort();
        }
#endif
        return rc;
    }
#if !OPENXML_ENABLE_SHEET
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(w->gate);
    w->row_scratch.clear();
    if (cell_count > 0) {
        if (!w->row_scratch.reserve(cell_count)) return OPENXML_ERR_BUDGET_EXCEEDED;
        for (uint32_t i = 0; i < cell_count; ++i) {
            const auto& in = cells[i];
            if (int rc = validate_optional_str(in.text_or_formula); rc != OPENXML_OK) return rc;
            Cell c{};
            c.kind = in.kind;
            c.text = str_view(in.text_or_formula);
            c.number = in.number_val;
            c.boolean = in.bool_val;
            c.error = in.error_code;
            c.style = in.style_xf_id;
            c.apply_style = in.apply_style_xf != 0;
            if (!w->row_scratch.push(c)) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
    }
    return status(w->cursor.write_row(
        std::span<const Cell>(w->row_scratch.data(), w->row_scratch.size()), cancel.get()));
#endif
}

int32_t openxml_sheet_stream_writer_end_sheet(
        openxml_sheet_stream_writer_t* writer_handle, const openxml_cancel_t* cancel_handle) {
    Pin<openxml_sheet_stream_writer_t> w(writer_handle);
    if (!w) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, w->env);
    if (int rc = cancel.check(); rc != OPENXML_OK) {
#if OPENXML_ENABLE_SHEET
        if (rc == OPENXML_ERR_CANCELLED) {
            std::lock_guard lock(w->gate);
            w->cursor.abort();
        }
#endif
        return rc;
    }
#if !OPENXML_ENABLE_SHEET
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(w->gate);
    return status(w->cursor.end_sheet(cancel.get()));
#endif
}

int32_t openxml_sheet_stream_writer_finish(
        openxml_sheet_stream_writer_t* writer_handle, openxml_sheet_stream_stats_t* stats,
        const openxml_cancel_t* cancel_handle) {
    Pin<openxml_sheet_stream_writer_t> w(writer_handle);
    if (!w) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, w->env);
    if (int rc = cancel.check(); rc != OPENXML_OK) {
#if OPENXML_ENABLE_SHEET
        if (rc == OPENXML_ERR_CANCELLED) {
            std::lock_guard lock(w->gate);
            w->cursor.abort();
        }
#endif
        return rc;
    }
#if !OPENXML_ENABLE_SHEET
    (void)stats;
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(w->gate);
    // finish() publishes the archive. Reject invalid outputs while the writer is still retryable.
    uint32_t caller_size{};
    if (int rc = validate_stats_output(stats, caller_size)) return rc;
    SheetStreamCursorStats s{};
    auto r = w->cursor.finish(stats ? &s : nullptr, cancel.get());
    if (!r) return status(r.error());
    if (stats) fill_stats(s, stats, caller_size);
    return OPENXML_OK;
#endif
}

int32_t openxml_sheet_stream_writer_abort(openxml_sheet_stream_writer_t* writer_handle) {
    Pin<openxml_sheet_stream_writer_t> w(writer_handle);
    if (!w) return OPENXML_ERR_STALE_LOCATOR;
#if !OPENXML_ENABLE_SHEET
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(w->gate);
    w->cursor.abort();
    return OPENXML_OK;
#endif
}

void openxml_sheet_stream_writer_release(openxml_sheet_stream_writer_t* writer_handle) {
    if (!writer_handle) return;
    (void)revoke(writer_handle);
}

int32_t openxml_sheet_stream_reader_open(
        openxml_env_t* env_handle, const openxml_str_t* path,
        const openxml_sheet_stream_reader_options_t* options,
        const openxml_cancel_t* cancel_handle,
        openxml_sheet_stream_reader_t** out) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (!path || !aligned(path)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int rc = validate_text(*path); rc != OPENXML_OK) return rc;
    if (!path->byte_len) return OPENXML_ERR_INVALID_ARGUMENT;

    Pin<openxml_env_t> env(env_handle);
    if (!env) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, *env);
    if (int rc = cancel.check(); rc != OPENXML_OK) return rc;

#if !OPENXML_ENABLE_SHEET
    (void)options;
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    SheetStreamReaderConfig cfg{};
    if (options) {
        openxml_sheet_stream_reader_options_t opts{};
        if (int rc = copy_input_prefix(options, opts)) return rc;
        if (opts.reserved_tail) return OPENXML_ERR_INVALID_ARGUMENT;

        if (opts.present_bits[0] & (UINT64_C(1) << 0)) {
            if (int rc = validate_optional_str(opts.sheet_locator); rc != OPENXML_OK) return rc;
            cfg.sheet_locator = str_view(opts.sheet_locator);
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 1)) {
            if (int rc = validate_optional_str(opts.temp_dir); rc != OPENXML_OK) return rc;
            cfg.temp_dir = str_view(opts.temp_dir);
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 2)) {
            cfg.max_zip_bytes = opts.max_zip_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 3)) {
            cfg.max_part_bytes = opts.max_part_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 4)) {
            cfg.max_row_bytes = opts.max_row_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 5)) {
            cfg.max_shared_string_bytes = opts.max_shared_string_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 6)) {
            cfg.max_shared_string_count = opts.max_shared_string_count;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 7)) {
            if (opts.max_cells_per_row == 0 || opts.max_cells_per_row > 16384u) {
                return OPENXML_ERR_INVALID_ARGUMENT;
            }
            cfg.max_cells_per_row = opts.max_cells_per_row;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 8)) {
            if (opts.start_row0 > 1048575u) return OPENXML_ERR_INVALID_ARGUMENT;
            cfg.start_row0 = opts.start_row0;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 9)) {
            if (opts.max_rows == 0 || opts.max_rows > 1048576u) return OPENXML_ERR_INVALID_ARGUMENT;
            cfg.max_rows = opts.max_rows;
        }
    }

    return acquire_initialized<openxml_sheet_stream_reader_t>(
        *env, Budget::staging, out,
        [&](openxml_sheet_stream_reader_t& r) noexcept {
            return status(r.cursor.open(*env, str_view(*path), cfg, cancel.get()));
        },
        *env);
#endif
}

int32_t openxml_sheet_stream_reader_next_row(
        openxml_sheet_stream_reader_t* reader_handle, uint32_t* out_step,
        openxml_sheet_stream_row_t* out_row, const openxml_cancel_t* cancel_handle) {
    if (!out_step || !out_row || !aligned(out_row)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_step = OPENXML_SHEET_STREAM_STEP_EOF;
    constexpr size_t min_size = offsetof(openxml_sheet_stream_row_t, present_bits) + sizeof(out_row->present_bits);
    const uint32_t caller_size = out_row->hdr.struct_size;
    if (caller_size < min_size || out_row->hdr.flags || out_row->hdr.abi_minor > OPENXML_ABI_MINOR) {
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    }
    if (has_unknown_bits(out_row->present_bits, (UINT64_C(1) << 2) - 1u)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;

    Pin<openxml_sheet_stream_reader_t> r(reader_handle);
    if (!r) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, r->env);
    if (int rc = cancel.check(); rc != OPENXML_OK) return rc;

#if !OPENXML_ENABLE_SHEET
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(r->gate);
    bool has_row = false;
    using Cells = ox::Vec<openxml_sheet_stream_cell_t>;
    SheetStreamCursorRow row{};
    row.context = &r->c_cells;
    row.reserve = [](void* raw, std::size_t count) noexcept {
        auto& cells = *static_cast<Cells*>(raw);
#ifdef OPENXML_HANDLE_PROBES
        if (count > ox::abi::probe::row_cell_limit) return false;
#endif
        cells.clear();
        return !count || cells.append_uninitialized(count).has_value();
    };
    row.put = [](void* raw, std::size_t i, const SheetStreamCursorCell& src) noexcept {
        auto& dst = (*static_cast<Cells*>(raw))[i];
        dst = {};
        dst.text.ptr = src.text.data();
        dst.text.byte_len = static_cast<uint32_t>(src.text.size());
        dst.number_value = src.number_value;
        dst.cell_col0 = src.cell_col0;
        dst.kind = src.kind;
        dst.bool_value = src.bool_value;
        dst.error_code = src.error_code;
    };
    auto res = r->cursor.next_row(has_row, row, cancel.get());
    if (!res) return status(res.error());

    openxml_sheet_stream_row_t full{};
    full.cells.elem_stride = sizeof(openxml_sheet_stream_cell_t);
    full.hdr.struct_size = std::min<uint32_t>(caller_size, static_cast<uint32_t>(sizeof(full)));
    full.hdr.abi_minor = OPENXML_ABI_MINOR;

    if (!has_row) {
        *out_step = OPENXML_SHEET_STREAM_STEP_EOF;
        write_extensible_output(out_row, caller_size, full);
        return OPENXML_OK;
    }

    if (caller_size >= offsetof(openxml_sheet_stream_row_t, cells) + sizeof(full.cells)) {
        full.cells.ptr = r->c_cells.size() == 0 ? nullptr : r->c_cells.data();
        full.cells.len = static_cast<uint32_t>(r->c_cells.size());
        full.present_bits[0] |= UINT64_C(1) << 0;
    }
    if (caller_size >= offsetof(openxml_sheet_stream_row_t, index_row0) + sizeof(full.index_row0)) {
        full.index_row0 = row.index_row0;
        full.present_bits[0] |= UINT64_C(1) << 1;
    }
    write_extensible_output(out_row, caller_size, full);
    *out_step = OPENXML_SHEET_STREAM_STEP_ROW;
    return OPENXML_OK;
#endif
}

int32_t openxml_sheet_stream_reader_stats(
        const openxml_sheet_stream_reader_t* reader_handle, openxml_sheet_stream_stats_t* stats) {
    if (!stats) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin<openxml_sheet_stream_reader_t> r(reader_handle);
    if (!r) return OPENXML_ERR_STALE_LOCATOR;
#if !OPENXML_ENABLE_SHEET
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(r->gate);
    uint32_t caller_size{};
    if (int rc = validate_stats_output(stats, caller_size)) return rc;
    fill_stats(r->cursor.stats(), stats, caller_size);
    return OPENXML_OK;
#endif
}

void openxml_sheet_stream_reader_release(openxml_sheet_stream_reader_t* reader_handle) {
    if (!reader_handle) return;
    (void)revoke(reader_handle);
}

#if OPENXML_ENABLE_DECK
static int fill_slide_stats(const SlideReaderStatsData& src, openxml_slide_reader_stats_t* out) noexcept {
    if (!out) return OPENXML_OK;
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    constexpr size_t min_size = offsetof(openxml_slide_reader_stats_t, present_bits) + sizeof(out->present_bits);
    const uint32_t caller_size = out->hdr.struct_size;
    if (caller_size < min_size || out->hdr.flags || out->hdr.abi_minor > OPENXML_ABI_MINOR) {
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    }
    if (has_unknown_bits(out->present_bits, (UINT64_C(1) << 6) - 1u)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    openxml_slide_reader_stats_t full{};
    full.hdr.struct_size = std::min<uint32_t>(caller_size, static_cast<uint32_t>(sizeof(full)));
    full.hdr.abi_minor = OPENXML_ABI_MINOR;
    if (caller_size >= offsetof(openxml_slide_reader_stats_t, slides_read) + sizeof(full.slides_read)) {
        full.slides_read = src.slides_read;
        full.present_bits[0] |= UINT64_C(1) << 0;
    }
    if (caller_size >= offsetof(openxml_slide_reader_stats_t, slides_total) + sizeof(full.slides_total)) {
        full.slides_total = src.slides_total;
        full.present_bits[0] |= UINT64_C(1) << 1;
    }
    if (caller_size >= offsetof(openxml_slide_reader_stats_t, shapes_read) + sizeof(full.shapes_read)) {
        full.shapes_read = src.shapes_read;
        full.present_bits[0] |= UINT64_C(1) << 2;
    }
    if (caller_size >= offsetof(openxml_slide_reader_stats_t, zip_bytes) + sizeof(full.zip_bytes)) {
        full.zip_bytes = src.zip_bytes;
        full.present_bits[0] |= UINT64_C(1) << 3;
    }
    if (caller_size >= offsetof(openxml_slide_reader_stats_t, uncompressed_bytes) + sizeof(full.uncompressed_bytes)) {
        full.uncompressed_bytes = src.uncompressed_bytes;
        full.present_bits[0] |= UINT64_C(1) << 4;
    }
    if (caller_size >= offsetof(openxml_slide_reader_stats_t, peak_slide_bytes) + sizeof(full.peak_slide_bytes)) {
        full.peak_slide_bytes = src.peak_slide_bytes;
        full.present_bits[0] |= UINT64_C(1) << 5;
    }
    write_extensible_output(out, caller_size, full);
    return OPENXML_OK;
}
#endif

int32_t openxml_slide_reader_open(
        openxml_env_t* env_handle, const openxml_str_t* path,
        const openxml_slide_reader_options_t* options,
        const openxml_cancel_t* cancel_handle,
        openxml_slide_reader_t** out) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (!path || !aligned(path)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int rc = validate_text(*path); rc != OPENXML_OK) return rc;
    if (!path->byte_len) return OPENXML_ERR_INVALID_ARGUMENT;

    Pin<openxml_env_t> env(env_handle);
    if (!env) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, *env);
    if (int rc = cancel.check(); rc != OPENXML_OK) return rc;

#if !OPENXML_ENABLE_DECK
    (void)options;
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    SlideReaderConfig cfg{};
    if (options) {
        openxml_slide_reader_options_t opts{};
        if (int rc = copy_input_prefix(options, opts)) return rc;
        if (opts.reserved_flags || opts.reserved_pad || opts.reserved_tail) return OPENXML_ERR_INVALID_ARGUMENT;

        if (opts.present_bits[0] & (UINT64_C(1) << 0)) {
            cfg.max_zip_bytes = opts.max_zip_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 1)) {
            cfg.max_slide_index_bytes = opts.max_slide_index_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 2)) {
            cfg.max_relationship_bytes = opts.max_relationship_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 3)) {
            cfg.max_slide_bytes = opts.max_slide_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 4)) {
            cfg.max_notes_bytes = opts.max_notes_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 5)) {
            cfg.start_slide0 = opts.start_slide0;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 6)) {
            cfg.max_slides = opts.max_slides;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 7)) {
            if (opts.include_notes > OPENXML_TRIBOOL_YES) return OPENXML_ERR_INVALID_ARGUMENT;
            cfg.include_notes = (opts.include_notes == OPENXML_TRIBOOL_YES);
        }
    }

    return acquire_initialized<openxml_slide_reader_t>(
        *env, Budget::staging, out,
        [&](openxml_slide_reader_t& r) noexcept {
            return status(r.cursor.open(*env, str_view(*path), cfg, cancel.get()));
        },
        *env);
#endif
}

int32_t openxml_slide_reader_next(
        openxml_slide_reader_t* reader_handle, uint32_t* out_step,
        openxml_slide_stream_page_t* out_page, const openxml_cancel_t* cancel_handle) {
    if (!out_step || !out_page || !aligned(out_page)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_step = OPENXML_SLIDE_STREAM_STEP_EOF;
    constexpr size_t min_size = offsetof(openxml_slide_stream_page_t, present_bits) + sizeof(out_page->present_bits);
    const uint32_t caller_size = out_page->hdr.struct_size;
    if (caller_size < min_size || out_page->hdr.flags || out_page->hdr.abi_minor > OPENXML_ABI_MINOR) {
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    }
    if (has_unknown_bits(out_page->present_bits, (UINT64_C(1) << 7) - 1u)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;

    Pin<openxml_slide_reader_t> r(reader_handle);
    if (!r) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, r->env);
    if (int rc = cancel.check(); rc != OPENXML_OK) return rc;

#if !OPENXML_ENABLE_DECK
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(r->gate);
    bool has_slide = false;
    SlideReaderPageData* page = nullptr;
    auto res = r->cursor.next(has_slide, page, cancel.get());
    if (!res) return status(res.error());

    openxml_slide_stream_page_t full{};
    full.shapes.elem_stride = sizeof(openxml_slide_stream_shape_t);
    full.paragraphs.elem_stride = sizeof(openxml_str_t);
    full.hdr.struct_size = std::min<uint32_t>(caller_size, static_cast<uint32_t>(sizeof(full)));
    full.hdr.abi_minor = OPENXML_ABI_MINOR;

    if (!has_slide || !page) {
        *out_step = OPENXML_SLIDE_STREAM_STEP_EOF;
        write_extensible_output(out_page, caller_size, full);
        return OPENXML_OK;
    }

    r->c_shapes.clear();
    if (!r->c_shapes.reserve(page->shapes.size())) return OPENXML_ERR_BUDGET_EXCEEDED;
    for (std::size_t i = 0; i < page->shapes.size(); ++i) {
        const auto& s = page->shapes[i];
        openxml_slide_stream_shape_t dst{};
        dst.name.ptr = s.name.data();
        dst.name.byte_len = static_cast<uint32_t>(s.name.size());
        dst.id = s.id;
        dst.kind = s.kind;
        dst.group_depth = s.group_depth;
        dst.first_paragraph = s.first_paragraph;
        dst.paragraph_count = s.paragraph_count;
        if (!r->c_shapes.push(dst)) return OPENXML_ERR_BUDGET_EXCEEDED;
    }

    r->c_paragraphs.clear();
    if (!r->c_paragraphs.reserve(page->paragraphs.size())) return OPENXML_ERR_BUDGET_EXCEEDED;
    for (std::size_t i = 0; i < page->paragraphs.size(); ++i) {
        const auto& p = page->paragraphs[i];
        openxml_str_t dst{};
        dst.ptr = p.data();
        dst.byte_len = static_cast<uint32_t>(p.size());
        if (!r->c_paragraphs.push(dst)) return OPENXML_ERR_BUDGET_EXCEEDED;
    }

    if (caller_size >= offsetof(openxml_slide_stream_page_t, slide_index0) + sizeof(full.slide_index0)) {
        full.slide_index0 = page->slide_index0;
        full.present_bits[0] |= UINT64_C(1) << 0;
    }
    if (caller_size >= offsetof(openxml_slide_stream_page_t, slide_id) + sizeof(full.slide_id)) {
        full.slide_id = page->slide_id;
        full.present_bits[0] |= UINT64_C(1) << 1;
    }
    if (caller_size >= offsetof(openxml_slide_stream_page_t, part_uri) + sizeof(full.part_uri)) {
        full.part_uri.ptr = page->part_uri.data();
        full.part_uri.byte_len = static_cast<uint32_t>(page->part_uri.size());
        full.present_bits[0] |= UINT64_C(1) << 2;
    }
    if (caller_size >= offsetof(openxml_slide_stream_page_t, name) + sizeof(full.name)) {
        full.name.ptr = page->name.data();
        full.name.byte_len = static_cast<uint32_t>(page->name.size());
        full.present_bits[0] |= UINT64_C(1) << 3;
    }
    if (caller_size >= offsetof(openxml_slide_stream_page_t, notes) + sizeof(full.notes)) {
        full.notes.ptr = page->notes.data();
        full.notes.byte_len = static_cast<uint32_t>(page->notes.size());
        full.present_bits[0] |= UINT64_C(1) << 4;
    }
    if (caller_size >= offsetof(openxml_slide_stream_page_t, shapes) + sizeof(full.shapes)) {
        full.shapes.ptr = r->c_shapes.size() ? r->c_shapes.data() : nullptr;
        full.shapes.len = static_cast<uint32_t>(r->c_shapes.size());
        full.present_bits[0] |= UINT64_C(1) << 5;
    }
    if (caller_size >= offsetof(openxml_slide_stream_page_t, paragraphs) + sizeof(full.paragraphs)) {
        full.paragraphs.ptr = r->c_paragraphs.size() ? r->c_paragraphs.data() : nullptr;
        full.paragraphs.len = static_cast<uint32_t>(r->c_paragraphs.size());
        full.present_bits[0] |= UINT64_C(1) << 6;
    }
    write_extensible_output(out_page, caller_size, full);
    *out_step = OPENXML_SLIDE_STREAM_STEP_SLIDE;
    return OPENXML_OK;
#endif
}

int32_t openxml_slide_reader_skip(
        openxml_slide_reader_t* reader_handle, uint32_t count,
        uint32_t* out_skipped, const openxml_cancel_t* cancel_handle) {
    if (!out_skipped) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_skipped = 0;
    Pin<openxml_slide_reader_t> r(reader_handle);
    if (!r) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, r->env);
    if (int rc = cancel.check(); rc != OPENXML_OK) return rc;

#if !OPENXML_ENABLE_DECK
    (void)count;
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(r->gate);
    uint32_t skipped = 0;
    auto res = r->cursor.skip(count, skipped, cancel.get());
    if (!res) return status(res.error());
    *out_skipped = skipped;
    return OPENXML_OK;
#endif
}

int32_t openxml_slide_reader_stats(
        const openxml_slide_reader_t* reader_handle, openxml_slide_reader_stats_t* stats) {
    if (!stats) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin<openxml_slide_reader_t> r(reader_handle);
    if (!r) return OPENXML_ERR_STALE_LOCATOR;
#if !OPENXML_ENABLE_DECK
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(r->gate);
    return fill_slide_stats(r->cursor.stats(), stats);
#endif
}

void openxml_slide_reader_release(openxml_slide_reader_t* reader_handle) {
    if (!reader_handle) return;
    (void)revoke(reader_handle);
}

#if OPENXML_ENABLE_WORD
static int fill_word_story_stats(const WordStoryReaderStatsData& src,
                                 openxml_word_story_reader_stats_t* out) noexcept {
    if (!out) return OPENXML_OK;
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    constexpr size_t min_size = offsetof(openxml_word_story_reader_stats_t, present_bits) + sizeof(out->present_bits);
    const uint32_t caller_size = out->hdr.struct_size;
    if (caller_size < min_size || out->hdr.flags || out->hdr.abi_minor > OPENXML_ABI_MINOR) {
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    }
    if (has_unknown_bits(out->present_bits, (UINT64_C(1) << 8) - 1u)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    openxml_word_story_reader_stats_t full{};
    full.hdr.struct_size = std::min<uint32_t>(caller_size, static_cast<uint32_t>(sizeof(full)));
    full.hdr.abi_minor = OPENXML_ABI_MINOR;
    if (caller_size >= offsetof(openxml_word_story_reader_stats_t, paragraphs_read) + sizeof(full.paragraphs_read)) {
        full.paragraphs_read = src.paragraphs_read;
        full.present_bits[0] |= UINT64_C(1) << 0;
    }
    if (caller_size >= offsetof(openxml_word_story_reader_stats_t, paragraphs_scanned) + sizeof(full.paragraphs_scanned)) {
        full.paragraphs_scanned = src.paragraphs_scanned;
        full.present_bits[0] |= UINT64_C(1) << 1;
    }
    if (caller_size >= offsetof(openxml_word_story_reader_stats_t, zip_bytes) + sizeof(full.zip_bytes)) {
        full.zip_bytes = src.zip_bytes;
        full.present_bits[0] |= UINT64_C(1) << 2;
    }
    if (caller_size >= offsetof(openxml_word_story_reader_stats_t, declared_bytes) + sizeof(full.declared_bytes)) {
        full.declared_bytes = src.declared_bytes;
        full.present_bits[0] |= UINT64_C(1) << 3;
    }
    if (caller_size >= offsetof(openxml_word_story_reader_stats_t, inflated_bytes) + sizeof(full.inflated_bytes)) {
        full.inflated_bytes = src.inflated_bytes;
        full.present_bits[0] |= UINT64_C(1) << 4;
    }
    if (caller_size >= offsetof(openxml_word_story_reader_stats_t, peak_parser_bytes) + sizeof(full.peak_parser_bytes)) {
        full.peak_parser_bytes = src.peak_parser_bytes;
        full.present_bits[0] |= UINT64_C(1) << 5;
    }
    if (caller_size >= offsetof(openxml_word_story_reader_stats_t, part_uri) + sizeof(full.part_uri)) {
        full.part_uri.ptr = src.part_uri.data();
        full.part_uri.byte_len = static_cast<uint32_t>(src.part_uri.size());
        full.present_bits[0] |= UINT64_C(1) << 6;
    }
    if (caller_size >= offsetof(openxml_word_story_reader_stats_t, scope) + sizeof(full.scope)) {
        full.scope = src.scope;
        full.present_bits[0] |= UINT64_C(1) << 7;
    }
    write_extensible_output(out, caller_size, full);
    return OPENXML_OK;
}
#endif

int32_t openxml_word_story_reader_open(
        openxml_env_t* env_handle, const openxml_str_t* path,
        const openxml_word_story_reader_options_t* options,
        const openxml_cancel_t* cancel_handle,
        openxml_word_story_reader_t** out) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (!path || !aligned(path)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int rc = validate_text(*path); rc != OPENXML_OK) return rc;
    if (!path->byte_len) return OPENXML_ERR_INVALID_ARGUMENT;

    Pin<openxml_env_t> env(env_handle);
    if (!env) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, *env);
    if (int rc = cancel.check(); rc != OPENXML_OK) return rc;

#if !OPENXML_ENABLE_WORD
    (void)options;
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    WordStoryReaderConfig cfg{};
    if (options) {
        openxml_word_story_reader_options_t opts{};
        if (int rc = copy_input_prefix(options, opts)) return rc;
        if (opts.reserved_tail) return OPENXML_ERR_INVALID_ARGUMENT;

        if (opts.present_bits[0] & (UINT64_C(1) << 0)) {
            if (int rc = validate_optional_str(opts.part_uri); rc != OPENXML_OK) return rc;
            cfg.part_uri = str_view(opts.part_uri);
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 1)) {
            cfg.max_zip_bytes = opts.max_zip_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 2)) {
            cfg.max_relationship_bytes = opts.max_relationship_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 3)) {
            cfg.max_part_bytes = opts.max_part_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 4)) {
            cfg.max_paragraph_group_bytes = opts.max_paragraph_group_bytes;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 5)) {
            cfg.offset = opts.offset;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 6)) {
            cfg.limit = opts.limit;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 7)) {
            cfg.part_index = opts.part_index;
        }
        if (opts.present_bits[0] & (UINT64_C(1) << 8)) {
            if (opts.scope > OPENXML_WORD_STORY_SCOPE_COMMENT) return OPENXML_ERR_INVALID_ARGUMENT;
            cfg.scope = opts.scope;
        }
    }

    return acquire_initialized<openxml_word_story_reader_t>(
        *env, Budget::staging, out,
        [&](openxml_word_story_reader_t& r) noexcept {
            return status(r.cursor.open(*env, str_view(*path), cfg, cancel.get()));
        },
        *env);
#endif
}

int32_t openxml_word_story_reader_next(
        openxml_word_story_reader_t* reader_handle, uint32_t* out_step,
        openxml_word_story_paragraph_t* out_paragraph, const openxml_cancel_t* cancel_handle) {
    if (!out_step || !out_paragraph || !aligned(out_paragraph)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_step = OPENXML_WORD_STORY_STEP_EOF;
    constexpr size_t min_size = offsetof(openxml_word_story_paragraph_t, present_bits) + sizeof(out_paragraph->present_bits);
    const uint32_t caller_size = out_paragraph->hdr.struct_size;
    if (caller_size < min_size || out_paragraph->hdr.flags || out_paragraph->hdr.abi_minor > OPENXML_ABI_MINOR) {
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    }
    if (has_unknown_bits(out_paragraph->present_bits, (UINT64_C(1) << 8) - 1u)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;

    Pin<openxml_word_story_reader_t> r(reader_handle);
    if (!r) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, r->env);
    if (int rc = cancel.check(); rc != OPENXML_OK) return rc;

#if !OPENXML_ENABLE_WORD
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(r->gate);
    uint32_t step = OPENXML_WORD_STORY_STEP_EOF;
    WordStoryParagraphData data{};
    auto res = r->cursor.next(step, data, cancel.get());
    if (!res) return status(res.error());

    openxml_word_story_paragraph_t full{};
    full.hdr.struct_size = std::min<uint32_t>(caller_size, static_cast<uint32_t>(sizeof(full)));
    full.hdr.abi_minor = OPENXML_ABI_MINOR;
    if (step == OPENXML_WORD_STORY_STEP_PARAGRAPH) {
        if (caller_size >= offsetof(openxml_word_story_paragraph_t, part_uri) + sizeof(full.part_uri)) {
            full.part_uri.ptr = data.part_uri.data();
            full.part_uri.byte_len = static_cast<uint32_t>(data.part_uri.size());
            full.present_bits[0] |= UINT64_C(1) << 0;
        }
        if (caller_size >= offsetof(openxml_word_story_paragraph_t, paragraph_id) + sizeof(full.paragraph_id)) {
            full.paragraph_id.ptr = data.paragraph_id.data();
            full.paragraph_id.byte_len = static_cast<uint32_t>(data.paragraph_id.size());
            full.present_bits[0] |= UINT64_C(1) << 1;
        }
        if (caller_size >= offsetof(openxml_word_story_paragraph_t, record_id) + sizeof(full.record_id)) {
            full.record_id.ptr = data.record_id.data();
            full.record_id.byte_len = static_cast<uint32_t>(data.record_id.size());
            full.present_bits[0] |= UINT64_C(1) << 2;
        }
        if (caller_size >= offsetof(openxml_word_story_paragraph_t, text) + sizeof(full.text)) {
            full.text.ptr = data.text.data();
            full.text.byte_len = static_cast<uint32_t>(data.text.size());
            full.present_bits[0] |= UINT64_C(1) << 3;
        }
        if (caller_size >= offsetof(openxml_word_story_paragraph_t, ordinal) + sizeof(full.ordinal)) {
            full.ordinal = data.ordinal;
            full.present_bits[0] |= UINT64_C(1) << 4;
        }
        if (caller_size >= offsetof(openxml_word_story_paragraph_t, table_depth) + sizeof(full.table_depth)) {
            full.table_depth = data.table_depth;
            full.present_bits[0] |= UINT64_C(1) << 5;
        }
        if (caller_size >= offsetof(openxml_word_story_paragraph_t, textbox_depth) + sizeof(full.textbox_depth)) {
            full.textbox_depth = data.textbox_depth;
            full.present_bits[0] |= UINT64_C(1) << 6;
        }
        if (caller_size >= offsetof(openxml_word_story_paragraph_t, scope) + sizeof(full.scope)) {
            full.scope = data.scope;
            full.present_bits[0] |= UINT64_C(1) << 7;
        }
    }
    write_extensible_output(out_paragraph, caller_size, full);
    *out_step = step;
    return OPENXML_OK;
#endif
}

int32_t openxml_word_story_reader_skip(
        openxml_word_story_reader_t* reader_handle, uint64_t count,
        uint64_t* out_skipped, const openxml_cancel_t* cancel_handle) {
    if (!out_skipped) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_skipped = 0;
    Pin<openxml_word_story_reader_t> r(reader_handle);
    if (!r) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation cancel(cancel_handle, r->env);
    if (int rc = cancel.check(); rc != OPENXML_OK) return rc;

#if !OPENXML_ENABLE_WORD
    (void)count;
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(r->gate);
    uint64_t skipped = 0;
    auto res = r->cursor.skip(count, skipped, cancel.get());
    if (!res) return status(res.error());
    *out_skipped = skipped;
    return OPENXML_OK;
#endif
}

int32_t openxml_word_story_reader_stats(
        const openxml_word_story_reader_t* reader_handle, openxml_word_story_reader_stats_t* stats) {
    if (!stats) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin<openxml_word_story_reader_t> r(reader_handle);
    if (!r) return OPENXML_ERR_STALE_LOCATOR;
#if !OPENXML_ENABLE_WORD
    return OPENXML_ERR_FEATURE_DISABLED;
#else
    std::lock_guard lock(r->gate);
    return fill_word_story_stats(r->cursor.stats(), stats);
#endif
}

void openxml_word_story_reader_release(openxml_word_story_reader_t* reader_handle) {
    if (!reader_handle) return;
    (void)revoke(reader_handle);
}

} // extern "C"
