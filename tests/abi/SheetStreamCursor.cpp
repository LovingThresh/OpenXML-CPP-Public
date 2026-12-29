#include <openxml/c/openxml_stream.h>
#ifdef OPENXML_HANDLE_PROBES
#include "HandleProbe.hpp"
#endif
#ifdef OPENXML_STREAM_PROBES
#include "StreamZipProbe.hpp"
#include <chrono>
#include <semaphore>
#include <thread>
#endif

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "SheetStreamCursor:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace {

openxml_str_t sv(const char* p) noexcept {
    openxml_str_t s{};
    s.ptr = p;
    s.byte_len = static_cast<uint32_t>(std::strlen(p));
    return s;
}

openxml_str_t sv(const std::string& str) noexcept {
    openxml_str_t s{};
    s.ptr = str.data();
    s.byte_len = static_cast<uint32_t>(str.size());
    return s;
}

std::string to_str(openxml_str_t s) {
    return (s.ptr && s.byte_len) ? std::string(s.ptr, s.byte_len) : std::string();
}

openxml_cell_value_t cell_num(double v) noexcept {
    openxml_cell_value_t c{};
    c.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
    c.number_val = v;
    return c;
}

openxml_cell_value_t cell_text(const char* p) noexcept {
    openxml_cell_value_t c{};
    c.kind = OPENXML_CELL_VALUE_KIND_TEXT;
    c.text_or_formula = sv(p);
    return c;
}

openxml_cell_value_t cell_text(const std::string& s) noexcept {
    openxml_cell_value_t c{};
    c.kind = OPENXML_CELL_VALUE_KIND_TEXT;
    c.text_or_formula = sv(s);
    return c;
}

openxml_cell_value_t cell_bool(bool b) noexcept {
    openxml_cell_value_t c{};
    c.kind = OPENXML_CELL_VALUE_KIND_BOOL;
    c.bool_val = b ? 1u : 0u;
    return c;
}

openxml_cell_value_t cell_formula(const char* f) noexcept {
    openxml_cell_value_t c{};
    c.kind = OPENXML_CELL_VALUE_KIND_FORMULA;
    c.text_or_formula = sv(f);
    return c;
}

openxml_cell_value_t cell_error(uint8_t code) noexcept {
    openxml_cell_value_t c{};
    c.kind = OPENXML_CELL_VALUE_KIND_ERROR;
    c.error_code = code;
    return c;
}

void remove_quiet(const std::filesystem::path& p) noexcept {
    std::error_code ec;
    std::filesystem::remove_all(p, ec);
}

std::string file_bytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

int check_sst(openxml_env_t* env, const std::string& path, unsigned references, unsigned unique) {
    const auto archive = file_bytes(path);
    openxml_doc_t* doc{};
    REQUIRE(openxml_doc_open_zip(env, archive.data(), archive.size(), nullptr, &doc) == OPENXML_OK);
    const auto uri = sv("xl/sharedStrings.xml");
    openxml_blob_lease_t* part{};
    REQUIRE(openxml_doc_part(doc, &uri, &part, nullptr) == OPENXML_OK);
    const void* bytes{};
    uint64_t size{};
    REQUIRE(openxml_blob_data(part, &bytes, &size) == OPENXML_OK);
    const std::string_view xml(static_cast<const char*>(bytes), static_cast<size_t>(size));
    REQUIRE(xml.find(" count=\"" + std::to_string(references) + "\"") != xml.npos);
    REQUIRE(xml.find(" uniqueCount=\"" + std::to_string(unique) + "\"") != xml.npos);
    unsigned entries = 0;
    for (size_t i = 0; (i = xml.find("<si>", i)) != xml.npos; i += 4) ++entries;
    REQUIRE(entries == unique);
    openxml_blob_release(part);
    openxml_doc_release(doc);
    return 0;
}

int test_stream_publication(openxml_env_t* env, const std::filesystem::path& dir) {
    openxml_doc_t* doc{};
    REQUIRE(openxml_doc_create(env, &doc) == OPENXML_OK);
    uint32_t state{};
    uint64_t revision{};
    REQUIRE(openxml_doc_state(doc, &state, &revision) == OPENXML_OK);
    const auto path = (dir / "export.xlsx").string();
    std::ofstream(path, std::ios::binary) << "old";
    // Two worksheets each containing a repeated 1 KiB string and an empty string.
    std::string pool = "namerowsAB" + std::string(1024, 'X');
    std::vector<openxml_value_node_t> nodes;
    auto add = [&](uint32_t parent, uint8_t kind, uint32_t key = 0, uint32_t len = 0,
                   uint32_t text = 0, uint32_t bytes = 0) {
        auto& n = nodes.emplace_back();
        n.parent_idx = parent;
        n.kind = kind;
        n.key_offset = key;
        n.key_len = len;
        n.text_offset = text;
        n.text_len = bytes;
        return static_cast<uint32_t>(nodes.size() - 1);
    };
    add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
    for (uint32_t i = 0; i < 2; ++i) {
        auto sheet = add(0, OPENXML_VALUE_KIND_OBJECT);
        add(sheet, OPENXML_VALUE_KIND_TEXT, 0, 4, 8 + i, 1);
        auto rows = add(sheet, OPENXML_VALUE_KIND_ARRAY, 4, 4);
        auto row = add(rows, OPENXML_VALUE_KIND_ARRAY);
        for (unsigned col = 0; col < 64; ++col) add(row, OPENXML_VALUE_KIND_TEXT, 0, 0, 10, 1024);
        add(row, OPENXML_VALUE_KIND_TEXT);
    }
    openxml_value_tree_t tree{};
    tree.hdr.struct_size = sizeof(tree);
    tree.nodes.ptr = nodes.data();
    tree.nodes.len = static_cast<uint32_t>(nodes.size());
    tree.nodes.elem_stride = sizeof(nodes[0]);
    tree.utf8_pool = sv(pool);
    openxml_cmd_sheet_stream_write_t req{};
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = 5;
    req.path = sv(path);
    req.sheets = &tree;
    req.string_storage = sv("shared");
    req.overwrite = OPENXML_TRIBOOL_YES;
    openxml_edit_receipt_t receipt{};
    auto write = [&](openxml_cancel_t* cancel) {
        return openxml_cmd_exec_cancelable(doc, nullptr, OPENXML_OP_SHEET_CELLS_STREAM_WRITE,
                                           &req, &receipt, nullptr, cancel);
    };
#ifdef OPENXML_STREAM_PROBES
    // Stop between closing the temporary file and replacing the destination.
    // Workers use the public API while the writer still owns its reservation.
    for (int mode = 0; mode < 3; ++mode) {
        openxml_doc_t* root{};
        REQUIRE(!openxml_env_record(env, 1));
        REQUIRE(!openxml_doc_create(env, &root));
        REQUIRE(!openxml_env_record(env, 0));
        openxml_view_t* old{};
        REQUIRE(!openxml_view_acquire(root, &old));
        openxml_cancel_t* token{};
        REQUIRE(!openxml_cancel_create(env, &token));
        struct Pause {
            std::binary_semaphore sealed{0}, resume{0};
            bool timed_out{};
            int rc{};
        } pause;
        std::thread writer([&] {
            auto& h = ox::opc::probe::stream;
            h.context = &pause;
            h.before_replace = [](void* context) noexcept {
                auto& p = *static_cast<Pause*>(context);
                p.sealed.release();
                p.timed_out = !p.resume.try_acquire_for(std::chrono::seconds(10));
            };
            openxml_edit_receipt_t output{};
            pause.rc = openxml_cmd_exec_cancelable(root, nullptr, OPENXML_OP_SHEET_CELLS_STREAM_WRITE,
                                                  &req, &output, nullptr, token);
            h = {};
        });
        if (!pause.sealed.try_acquire_for(std::chrono::seconds(10))) {
            pause.resume.release();
            writer.join();
            REQUIRE(false && "stream writer did not seal the temporary archive");
        }
        openxml_view_t* concurrent{};
        openxml_borrow_t old_ref{};
        openxml_tx_t* competing{};
        const auto state_rc = openxml_doc_state(root, &state, &revision);
        const auto view_rc = openxml_view_acquire(root, &concurrent);
        const auto borrow_rc = openxml_view_borrow(old, &old_ref);
        const auto tx_rc = openxml_tx_begin(root, nullptr, &competing);
        openxml_edit_receipt_t ignored{};
        const auto other_rc = openxml_cmd_exec(root, nullptr, OPENXML_OP_SHEET_CELLS_STREAM_WRITE,
                                               &req, &ignored, nullptr);
        if (mode == 0) openxml_cancel_request(token);
        if (mode == 1) openxml_doc_release(root);
        openxml_cancel_release(token); // the in-flight command must retain its own pin
        pause.resume.release();
        writer.join();
        REQUIRE(!pause.timed_out);
        REQUIRE(!state_rc && state == OPENXML_DOC_STATE_PUBLISHING);
        REQUIRE(!view_rc && !borrow_rc && old_ref.revision == revision);
        REQUIRE(tx_rc == OPENXML_ERR_TX_CONFLICT && !competing && other_rc == OPENXML_ERR_TX_CONFLICT);
        REQUIRE(pause.rc == (mode == 0 ? OPENXML_ERR_CANCELLED :
                             mode == 1 ? OPENXML_ERR_DOC_DETACHED : OPENXML_OK));
        REQUIRE(!openxml_view_borrow(old, &old_ref));
        openxml_view_release(concurrent);
        openxml_view_release(old);
        if (mode != 1) {
            REQUIRE(!openxml_doc_state(root, &state, &revision) && state == OPENXML_DOC_STATE_READY);
            openxml_doc_t* replay{};
            REQUIRE(!openxml_doc_replay(root, &replay));
            openxml_doc_release(replay);
            openxml_doc_release(root);
        }
        if (mode < 2) REQUIRE(file_bytes(path) == "old");
        else REQUIRE(!check_sst(env, path, 130, 2));
        for (const auto& entry : std::filesystem::directory_iterator(dir)) REQUIRE(entry.path() == path);
    }
    std::ofstream(path, std::ios::binary) << "old";
    auto& hooks = ox::opc::probe::stream;
    auto cancel = [](void* token) noexcept { openxml_cancel_request(static_cast<openxml_cancel_t*>(token)); };
    for (int phase = 0; phase < 3; ++phase) {
        openxml_cancel_t* token{};
        REQUIRE(openxml_cancel_create(env, &token) == OPENXML_OK);
        hooks = {};
        hooks.context = token;
        if (phase == 0) hooks.fail_close = true;
        if (phase == 1) hooks.before_replace = cancel;
        if (phase == 2) hooks.after_replace = cancel;
        const int rc = write(token);
        hooks = {};
        openxml_cancel_release(token);
        REQUIRE(rc == (phase == 0 ? OPENXML_ERR_MALFORMED_ARCHIVE :
                       phase == 1 ? OPENXML_ERR_CANCELLED : OPENXML_OK));
        if (phase < 2) REQUIRE(file_bytes(path) == "old");
        for (const auto& entry : std::filesystem::directory_iterator(dir)) REQUIRE(entry.path() == path);
    }
#else
    REQUIRE(write(nullptr) == OPENXML_OK);
#endif
    REQUIRE(receipt.changed == 2 && receipt.revision == revision);
    REQUIRE(check_sst(env, path, 130, 2) == 0);
    req.overwrite = OPENXML_TRIBOOL_NO;
    REQUIRE(write(nullptr) == OPENXML_ERR_TX_CONFLICT);
    uint64_t after{};
    REQUIRE(openxml_doc_state(doc, &state, &after) == OPENXML_OK && after == revision);
    openxml_view_t* view{};
    REQUIRE(openxml_view_acquire(doc, &view) == OPENXML_OK);
    openxml_cmd_sheet_stream_read_t read{};
    read.hdr.struct_size = sizeof(read);
    read.path = sv(path);
    read.present_bits[0] = 2;
    read.max_archive_bytes = std::filesystem::file_size(path) - 1;
    openxml_result_t* result{};
    REQUIRE(openxml_sheet_cells_stream_read(view, &read, &result, nullptr) == OPENXML_ERR_SECURITY_LIMIT);
    REQUIRE(!result);
    ++read.max_archive_bytes;
#ifdef OPENXML_HANDLE_PROBES
    ox::abi::probe::result_pool_limit = 1024;
    const auto too_large = openxml_sheet_cells_stream_read(view, &read, &result, nullptr);
    ox::abi::probe::result_pool_limit = UINT32_MAX;
    REQUIRE(too_large == OPENXML_ERR_SECURITY_LIMIT && !result);
    uint64_t used{}, cap{};
    REQUIRE(openxml_env_budget(env, OPENXML_BUDGET_BLOB_LEASES, &used, &cap) == OPENXML_OK && !used);
#endif
#ifdef OPENXML_STREAM_PROBES
    struct Replace {
        std::string from, to;
        std::error_code error;
        bool attempted{};
    } replacement{(dir / "different.xlsx").string(), path, {}, false};
    req.path = sv(replacement.from);
    pool[10] = 'Y';
    REQUIRE(write(nullptr) == OPENXML_OK);
    hooks = {};
    hooks.context = &replacement;
    hooks.before_related_entry = [](void* ctx) noexcept {
        auto& r = *static_cast<Replace*>(ctx);
        r.attempted = true;
        std::filesystem::rename(r.from, r.to, r.error);
    };
#endif
    REQUIRE(openxml_sheet_cells_stream_read(view, &read, &result, nullptr) == OPENXML_OK);
#ifdef OPENXML_STREAM_PROBES
    REQUIRE(replacement.attempted && hooks.opens == 1);
#ifndef _WIN32
    REQUIRE(!replacement.error);
#endif
    hooks = {};
#endif
    const auto* value = openxml_result_as_value(result);
    REQUIRE(value && value->nodes.len == 4 + 3 + 65 * 3 && value->utf8_pool.byte_len < 1100);
    const std::string_view text(value->utf8_pool.ptr, value->utf8_pool.byte_len);
    const auto* items = static_cast<const openxml_value_node_t*>(value->nodes.ptr);
    unsigned values = 0;
    for (uint32_t i = 0; i < value->nodes.len; ++i) {
        const auto& n = items[i];
        REQUIRE(i == 0 ? n.parent_idx == UINT32_MAX : n.parent_idx < i);
        REQUIRE(uint64_t(n.key_offset) + n.key_len <= text.size());
        REQUIRE(uint64_t(n.text_offset) + n.text_len <= text.size());
        if (text.substr(n.key_offset, n.key_len) != "value") continue;
        REQUIRE(n.kind == OPENXML_VALUE_KIND_TEXT);
        if (values++ < 64) REQUIRE(n.text_len == 1024 && text[n.text_offset] == 'X');
        else REQUIRE(n.text_len == 0);
    }
    REQUIRE(values == 65);
    openxml_result_release(result);
    openxml_view_release(view);
    openxml_doc_release(doc);
    return 0;
}

// Builds a minimal valid stored ZIP archive with one malformed worksheet XML to test parse errors.
void write_corrupt_xml_xlsx(const std::filesystem::path& path) {
    struct Entry {
        std::string name;
        std::string data;
        uint32_t offset{};
        uint32_t crc{};
    };
    auto crc32_simple = [](const std::string& s) -> uint32_t {
        uint32_t crc = 0xFFFFFFFFu;
        for (unsigned char b : s) {
            crc ^= b;
            for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
        return ~crc;
    };
    std::vector<Entry> entries = {
        {"xl/workbook.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\"?><workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><sheets><sheet name=\"Broken\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>"},
        {"xl/_rels/workbook.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/></Relationships>"},
        {"xl/worksheets/sheet1.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\"?><worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData><row r=\"1\"><c r=\"A1\"><v>42</v></c><c r=\"B1\" t=\"inlineStr\"><is><t>unclosed"},
    };
    std::string out;
    auto put16 = [&](uint16_t v) {
        out.push_back(static_cast<char>(v & 0xFFu));
        out.push_back(static_cast<char>((v >> 8) & 0xFFu));
    };
    auto put32 = [&](uint32_t v) {
        out.push_back(static_cast<char>(v & 0xFFu));
        out.push_back(static_cast<char>((v >> 8) & 0xFFu));
        out.push_back(static_cast<char>((v >> 16) & 0xFFu));
        out.push_back(static_cast<char>((v >> 24) & 0xFFu));
    };
    for (auto& e : entries) {
        e.offset = static_cast<uint32_t>(out.size());
        e.crc = crc32_simple(e.data);
        put32(0x04034b50u);
        put16(20u); put16(0u); put16(0u); put16(0u); put16(0u);
        put32(e.crc);
        put32(static_cast<uint32_t>(e.data.size()));
        put32(static_cast<uint32_t>(e.data.size()));
        put16(static_cast<uint16_t>(e.name.size()));
        put16(0u);
        out.append(e.name);
        out.append(e.data);
    }
    const uint32_t cd_off = static_cast<uint32_t>(out.size());
    for (const auto& e : entries) {
        put32(0x02014b50u);
        put16(20u); put16(20u); put16(0u); put16(0u); put16(0u); put16(0u);
        put32(e.crc);
        put32(static_cast<uint32_t>(e.data.size()));
        put32(static_cast<uint32_t>(e.data.size()));
        put16(static_cast<uint16_t>(e.name.size()));
        put16(0u); put16(0u); put16(0u); put16(0u);
        put32(0u);
        put32(e.offset);
        out.append(e.name);
    }
    const uint32_t cd_size = static_cast<uint32_t>(out.size()) - cd_off;
    put32(0x06054b50u);
    put16(0u); put16(0u);
    put16(static_cast<uint16_t>(entries.size()));
    put16(static_cast<uint16_t>(entries.size()));
    put32(cd_size);
    put32(cd_off);
    put16(0u);

    std::ofstream ofs(path, std::ios::binary);
    ofs.write(out.data(), static_cast<std::streamsize>(out.size()));
}

} // namespace

int test_sheet_stream_cursor() {
    openxml_env_t* env{};
    REQUIRE(openxml_env_create(nullptr, &env) == OPENXML_OK);

    const auto base_dir = std::filesystem::temp_directory_path() / "ox_stream_cursor_test";
    remove_quiet(base_dir);
    std::error_code ec;
    std::filesystem::create_directories(base_dir, ec);
    REQUIRE(!ec);
    REQUIRE(test_stream_publication(env, base_dir) == 0);

    // -----------------------------------------------------------------------
    // 1. 500,000-row streaming write + streaming read with O(1) bounded memory
    // -----------------------------------------------------------------------
    {
        const std::string xlsx_500k = (base_dir / "rows_500k.xlsx").string();
        openxml_str_t path = sv(xlsx_500k);
        openxml_sheet_stream_writer_options_t wopts{};
        openxml_sheet_stream_writer_options_init(&wopts);
        openxml_sheet_stream_writer_set_string_mode(&wopts, OPENXML_SHEET_STREAM_STRING_MODE_INLINE);
        openxml_sheet_stream_writer_set_compression_level(&wopts, 1);

        openxml_sheet_stream_writer_t* writer{};
        REQUIRE(openxml_sheet_stream_writer_create(env, &path, &wopts, nullptr, &writer) == OPENXML_OK);
        openxml_str_t sname = sv("BigData");
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(writer, &sname, nullptr) == OPENXML_OK);

        const std::string long_text = "A&B <tag> \"quoted\" " + std::string(180, 'x');
        uint64_t peak_staging_write = 0;
        constexpr uint32_t kTotalRows = 500000u;

        for (uint32_t r = 0; r < kTotalRows; ++r) {
            if (r % 1000u == 0u) {
                openxml_cell_value_t row[6] = {
                    cell_num(static_cast<double>(r)),
                    cell_text(long_text),
                    cell_bool((r & 1u) == 0u),
                    cell_formula("SUM(A1:A2)"),
                    cell_error(OPENXML_SHEET_ERROR_CODE_DIV_ZERO),
                    cell_num(static_cast<double>(r) * 0.25),
                };
                REQUIRE(openxml_sheet_stream_writer_write_row(writer, row, 6u, nullptr) == OPENXML_OK);
            } else {
                openxml_cell_value_t row[3] = {
                    cell_num(static_cast<double>(r)),
                    cell_text("ok"),
                    cell_num(static_cast<double>(r % 97u)),
                };
                REQUIRE(openxml_sheet_stream_writer_write_row(writer, row, 3u, nullptr) == OPENXML_OK);
            }
            if ((r & 65535u) == 0u) {
                uint64_t used = 0, limit = 0;
                REQUIRE(openxml_env_budget(env, OPENXML_BUDGET_STAGING, &used, &limit) == OPENXML_OK);
                if (used > peak_staging_write) peak_staging_write = used;
            }
        }
        REQUIRE(peak_staging_write < (2u << 20)); // Strictly O(1) bounded memory (< 2 MiB)

        REQUIRE(openxml_sheet_stream_writer_end_sheet(writer, nullptr) == OPENXML_OK);
        openxml_sheet_stream_stats_t wstats{};
        openxml_sheet_stream_stats_init(&wstats);
        REQUIRE(openxml_sheet_stream_writer_finish(writer, &wstats, nullptr) == OPENXML_OK);
        REQUIRE(wstats.rows_processed == kTotalRows);
        REQUIRE(wstats.sheet_count == 1u);
        REQUIRE(wstats.zip_bytes > 0u);
        REQUIRE(wstats.uncompressed_bytes > wstats.zip_bytes);
        openxml_sheet_stream_writer_release(writer);

        // Stream-read all 500,000 rows back in O(1) memory
        openxml_sheet_stream_reader_options_t ropts{};
        openxml_sheet_stream_reader_options_init(&ropts);
        openxml_sheet_stream_reader_t* reader{};
        REQUIRE(openxml_sheet_stream_reader_open(env, &path, &ropts, nullptr, &reader) == OPENXML_OK);

        uint64_t count = 0;
        uint64_t peak_staging_read = 0;
        uint64_t peak_decomp_read = 0;
        openxml_sheet_stream_row_t row{};
        for (;;) {
            openxml_sheet_stream_row_init(&row);
            uint32_t step = 0;
            const int32_t rc = openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr);
            if (openxml_stream_is_eof(rc, step)) {
                REQUIRE(!row.cells.ptr && !row.cells.len && row.cells.elem_stride == sizeof(openxml_sheet_stream_cell_t));
                break;
            }
            REQUIRE(openxml_stream_is_row(rc, step));
            REQUIRE(row.index_row0 == count);
            const auto* cells = static_cast<const openxml_sheet_stream_cell_t*>(row.cells.ptr);
            if (count == 0u || count == 1000u || count == 250000u) {
                REQUIRE(row.cells.len == 6u);
                REQUIRE(row.cells.elem_stride == sizeof(openxml_sheet_stream_cell_t));
                REQUIRE(cells[0].kind == OPENXML_CELL_VALUE_KIND_NUMBER);
                REQUIRE(std::fabs(cells[0].number_value - static_cast<double>(count)) < 1e-9);
                REQUIRE(cells[1].kind == OPENXML_CELL_VALUE_KIND_TEXT);
                REQUIRE(to_str(cells[1].text) == long_text);
                REQUIRE(cells[2].kind == OPENXML_CELL_VALUE_KIND_BOOL);
                REQUIRE(cells[2].bool_value == 1u);
                REQUIRE(cells[3].kind == OPENXML_CELL_VALUE_KIND_FORMULA);
                REQUIRE(to_str(cells[3].text) == "SUM(A1:A2)");
                REQUIRE(cells[4].kind == OPENXML_CELL_VALUE_KIND_ERROR);
                REQUIRE(cells[4].error_code == OPENXML_SHEET_ERROR_CODE_DIV_ZERO);
            } else if (count == kTotalRows - 1u) {
                REQUIRE(row.cells.len == 3u);
                REQUIRE(to_str(cells[1].text) == "ok");
            }
            if ((count & 65535u) == 0u) {
                uint64_t used = 0, limit = 0;
                REQUIRE(openxml_env_budget(env, OPENXML_BUDGET_STAGING, &used, &limit) == OPENXML_OK);
                if (used > peak_staging_read) peak_staging_read = used;
                REQUIRE(openxml_env_budget(env, OPENXML_BUDGET_DECOMPRESS, &used, &limit) == OPENXML_OK);
                if (used > peak_decomp_read) peak_decomp_read = used;
            }
            ++count;
        }
        REQUIRE(count == kTotalRows);
        REQUIRE(peak_staging_read < (2u << 20));
        REQUIRE(peak_decomp_read < (2u << 20));

        openxml_sheet_stream_stats_t rstats{};
        openxml_sheet_stream_stats_init(&rstats);
        REQUIRE(openxml_sheet_stream_reader_stats(reader, &rstats) == OPENXML_OK);
        REQUIRE(rstats.rows_processed == kTotalRows);
        openxml_sheet_stream_reader_release(reader);

        // Windowed read: last 5 rows
        openxml_sheet_stream_reader_options_t wnd{};
        openxml_sheet_stream_reader_options_init(&wnd);
        openxml_sheet_stream_reader_set_window(&wnd, kTotalRows - 5u, 5u);
        REQUIRE(openxml_sheet_stream_reader_open(env, &path, &wnd, nullptr, &reader) == OPENXML_OK);
        uint32_t wnd_rows = 0;
        for (;;) {
            openxml_sheet_stream_row_init(&row);
            uint32_t step = 0;
            const int32_t rc = openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr);
            if (openxml_stream_is_eof(rc, step)) break;
            REQUIRE(openxml_stream_is_row(rc, step));
            REQUIRE(row.index_row0 == kTotalRows - 5u + wnd_rows);
            ++wnd_rows;
        }
        REQUIRE(wnd_rows == 5u);
        openxml_sheet_stream_reader_release(reader);

        // Reader ZIP limit exceeded on the 500k file
        openxml_sheet_stream_reader_options_t zlim{};
        openxml_sheet_stream_reader_options_init(&zlim);
        openxml_sheet_stream_reader_set_limits(&zlim, 1024u, 0u, 0u, 0u);
        const int32_t zrc = openxml_sheet_stream_reader_open(env, &path, &zlim, nullptr, &reader);
        REQUIRE(openxml_stream_is_limit_exceeded(zrc) && reader == nullptr);

        // Reader part limit exceeded
        openxml_sheet_stream_reader_options_t plim{};
        openxml_sheet_stream_reader_options_init(&plim);
        openxml_sheet_stream_reader_set_limits(&plim, 0u, 4096u, 0u, 0u);
        const int32_t prc = openxml_sheet_stream_reader_open(env, &path, &plim, nullptr, &reader);
        REQUIRE(openxml_stream_is_limit_exceeded(prc) && reader == nullptr);

        // Reader row limit exceeded
        openxml_sheet_stream_reader_options_t rlim{};
        openxml_sheet_stream_reader_options_init(&rlim);
        openxml_sheet_stream_reader_set_limits(&rlim, 0u, 0u, 64u, 0u);
        REQUIRE(openxml_sheet_stream_reader_open(env, &path, &rlim, nullptr, &reader) == OPENXML_OK);
        openxml_sheet_stream_row_init(&row);
        uint32_t step = 0;
        const int32_t rrc = openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr);
        REQUIRE(openxml_stream_is_limit_exceeded(rrc));
        openxml_sheet_stream_reader_release(reader);
    }

    // -----------------------------------------------------------------------
    // 2. Single-column shared strings + multi-sheet round-trip
    // -----------------------------------------------------------------------
    {
        const std::string xlsx_sc = (base_dir / "single_col_shared.xlsx").string();
        openxml_str_t path = sv(xlsx_sc);
        openxml_sheet_stream_writer_options_t wopts{};
        openxml_sheet_stream_writer_options_init(&wopts);
        openxml_sheet_stream_writer_set_single_column_shared(&wopts, 1u);

        openxml_sheet_stream_writer_t* writer{};
        REQUIRE(openxml_sheet_stream_writer_create(env, &path, &wopts, nullptr, &writer) == OPENXML_OK);

        const char* cats[3] = {"Alpha", "Beta", "Gamma"};
        openxml_str_t s1 = sv("Main");
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(writer, &s1, nullptr) == OPENXML_OK);
        for (uint32_t i = 0; i < 60u; ++i) {
            std::string id = "row_" + std::to_string(i);
            openxml_cell_value_t row[2] = {cell_text(id), cell_text(cats[i % 3u])};
            REQUIRE(openxml_sheet_stream_writer_write_row(writer, row, 2u, nullptr) == OPENXML_OK);
        }
        REQUIRE(openxml_sheet_stream_writer_end_sheet(writer, nullptr) == OPENXML_OK);

        openxml_str_t s2 = sv("Summary");
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(writer, &s2, nullptr) == OPENXML_OK);
        openxml_cell_value_t srow[2] = {cell_text("total"), cell_text("Alpha")};
        REQUIRE(openxml_sheet_stream_writer_write_row(writer, srow, 2u, nullptr) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_end_sheet(writer, nullptr) == OPENXML_OK);

        openxml_sheet_stream_stats_t wstats{};
        openxml_sheet_stream_stats_init(&wstats);
        REQUIRE(openxml_sheet_stream_writer_finish(writer, &wstats, nullptr) == OPENXML_OK);
        REQUIRE(wstats.sheet_count == 2u);
        REQUIRE(wstats.shared_string_count == 3u); // Only col 1 ("Alpha", "Beta", "Gamma") deduplicated!
        openxml_sheet_stream_writer_release(writer);
        REQUIRE(check_sst(env, xlsx_sc, 61, 3) == 0);

        // Read sheet 2 by name
        openxml_sheet_stream_reader_options_t ropts{};
        openxml_sheet_stream_reader_options_init(&ropts);
        openxml_sheet_stream_reader_set_sheet(&ropts, sv("Summary"));
        openxml_sheet_stream_reader_t* reader{};
        REQUIRE(openxml_sheet_stream_reader_open(env, &path, &ropts, nullptr, &reader) == OPENXML_OK);
        openxml_sheet_stream_row_t row{};
        openxml_sheet_stream_row_init(&row);
        uint32_t step = 0;
        int32_t step_rc = openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr);
        REQUIRE(openxml_stream_is_row(step_rc, step));
        REQUIRE(row.cells.len == 2u);
        const auto* cells = static_cast<const openxml_sheet_stream_cell_t*>(row.cells.ptr);
        REQUIRE(to_str(cells[0].text) == "total");
        REQUIRE(to_str(cells[1].text) == "Alpha");
        openxml_sheet_stream_row_init(&row);
        step_rc = openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr);
        REQUIRE(openxml_stream_is_eof(step_rc, step));
        openxml_sheet_stream_reader_release(reader);

        // Reader shared string limit exceeded
        openxml_sheet_stream_reader_options_t slim{};
        openxml_sheet_stream_reader_options_init(&slim);
        openxml_sheet_stream_reader_set_limits(&slim, 0u, 0u, 0u, 8u);
        const int32_t src = openxml_sheet_stream_reader_open(env, &path, &slim, nullptr, &reader);
        REQUIRE(src == OPENXML_OK && reader);
        for (int retry = 0; retry < 2; ++retry) {
            openxml_sheet_stream_row_init(&row);
            REQUIRE(openxml_stream_is_limit_exceeded(openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr)));
        }
        openxml_sheet_stream_reader_release(reader);
    }

    // -----------------------------------------------------------------------
    // 3. Disk-spill shared strings + temp_dir quota enforcement
    // -----------------------------------------------------------------------
    {
        const std::string spill_dir = (base_dir / "spill").string();
        std::filesystem::create_directories(spill_dir, ec);
        REQUIRE(!ec);

        const std::string xlsx_spill = (base_dir / "spill.xlsx").string();
        openxml_str_t path = sv(xlsx_spill);
        openxml_sheet_stream_writer_options_t wopts{};
        openxml_sheet_stream_writer_options_init(&wopts);
        openxml_sheet_stream_writer_set_spill(&wopts, sv(spill_dir), 1024u, 1024u * 1024u);

        openxml_sheet_stream_writer_t* writer{};
        REQUIRE(openxml_sheet_stream_writer_create(env, &path, &wopts, nullptr, &writer) == OPENXML_OK);
        openxml_str_t sname = sv("Spill");
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(writer, &sname, nullptr) == OPENXML_OK);
        for (uint32_t i = 0; i < 300u; ++i) {
            std::string val = "spill_unique_string_payload_" + std::to_string(i);
            openxml_cell_value_t cell = cell_text(val);
            REQUIRE(openxml_sheet_stream_writer_write_row(writer, &cell, 1u, nullptr) == OPENXML_OK);
        }
        // The last value is well beyond the in-memory string cache.
        const auto repeated = cell_text("spill_unique_string_payload_299");
        for (int i = 0; i < 64; ++i) {
            REQUIRE(openxml_sheet_stream_writer_write_row(writer, &repeated, 1u, nullptr) == OPENXML_OK);
        }
        // Revisit the displaced prefix and churn through more than eight entries.
        for (uint32_t i = 30; i < 44; ++i) {
            const std::string val = "spill_unique_string_payload_" + std::to_string(i);
            const auto cell = cell_text(val);
            REQUIRE(openxml_sheet_stream_writer_write_row(writer, &cell, 1u, nullptr) == OPENXML_OK);
        }
        const auto tail = cell_text("tail");
        REQUIRE(openxml_sheet_stream_writer_write_row(writer, &tail, 1u, nullptr) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_write_row(writer, &tail, 1u, nullptr) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_end_sheet(writer, nullptr) == OPENXML_OK);
        openxml_sheet_stream_stats_t wstats{};
        openxml_sheet_stream_stats_init(&wstats);
        REQUIRE(openxml_sheet_stream_writer_finish(writer, &wstats, nullptr) == OPENXML_OK);
        REQUIRE(wstats.spilled_to_disk == 1u);
        REQUIRE(wstats.shared_string_count == 301u);
        REQUIRE(wstats.temp_spill_bytes > 0u);
        openxml_sheet_stream_writer_release(writer);

        // Comparing an on-disk entry must restore append position for later rows.
        REQUIRE(check_sst(env, xlsx_spill, 380, 301) == 0);
        openxml_sheet_stream_reader_t* reader{};
        REQUIRE(openxml_sheet_stream_reader_open(env, &path, nullptr, nullptr, &reader) == OPENXML_OK);
        uint32_t seen = 0;
        for (;;) {
            openxml_sheet_stream_row_t row{};
            openxml_sheet_stream_row_init(&row);
            uint32_t step = 0;
            const int32_t rc = openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr);
            if (openxml_stream_is_eof(rc, step)) break;
            REQUIRE(openxml_stream_is_row(rc, step));
            REQUIRE(row.cells.len == 1u);
            const auto* cells = static_cast<const openxml_sheet_stream_cell_t*>(row.cells.ptr);
            const auto index = seen < 300 ? seen : seen < 364 ? 299 : 30 + seen - 364;
            const auto expected = seen >= 378 ? "tail" : "spill_unique_string_payload_" + std::to_string(index);
            REQUIRE(to_str(cells[0].text) == expected);
            ++seen;
        }
        REQUIRE(seen == 380u);
        openxml_sheet_stream_reader_release(reader);

        // Temp quota exceeded leaves zero target file
        const std::string xlsx_quota = (base_dir / "spill_quota_fail.xlsx").string();
        openxml_str_t qpath = sv(xlsx_quota);
        openxml_sheet_stream_writer_options_t qopts{};
        openxml_sheet_stream_writer_options_init(&qopts);
        openxml_sheet_stream_writer_set_spill(&qopts, sv(spill_dir), 512u, 256u);
        REQUIRE(openxml_sheet_stream_writer_create(env, &qpath, &qopts, nullptr, &writer) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(writer, &sname, nullptr) == OPENXML_OK);
        int32_t qrc = OPENXML_OK;
        for (uint32_t i = 0; i < 50u && qrc == OPENXML_OK; ++i) {
            std::string val = "quota_payload_xxxxxxxxxxxxxxxx_" + std::to_string(i);
            openxml_cell_value_t cell = cell_text(val);
            qrc = openxml_sheet_stream_writer_write_row(writer, &cell, 1u, nullptr);
        }
        REQUIRE(openxml_stream_is_limit_exceeded(qrc));
        openxml_sheet_stream_writer_release(writer);
        REQUIRE(!std::filesystem::exists(xlsx_quota));
    }

    // -----------------------------------------------------------------------
    // 4. Immediate cancel (writer leaves zero target file; reader stops cleanly)
    // -----------------------------------------------------------------------
    {
        const std::string xlsx_cancel = (base_dir / "cancelled.xlsx").string();
        openxml_str_t path = sv(xlsx_cancel);
        openxml_cancel_t* cancel{};
        REQUIRE(openxml_cancel_create(env, &cancel) == OPENXML_OK);

        openxml_sheet_stream_writer_t* writer{};
        REQUIRE(openxml_sheet_stream_writer_create(env, &path, nullptr, cancel, &writer) == OPENXML_OK);
        openxml_str_t sname = sv("CancelMe");
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(writer, &sname, cancel) == OPENXML_OK);
        for (uint32_t i = 0; i < 50u; ++i) {
            openxml_cell_value_t c = cell_num(static_cast<double>(i));
            REQUIRE(openxml_sheet_stream_writer_write_row(writer, &c, 1u, cancel) == OPENXML_OK);
        }
        REQUIRE(openxml_cancel_request(cancel) == OPENXML_OK);
        openxml_cell_value_t c = cell_num(51.0);
        const int32_t crc = openxml_sheet_stream_writer_write_row(writer, &c, 1u, cancel);
        REQUIRE(openxml_stream_is_cancelled(crc));
        openxml_sheet_stream_writer_release(writer);
        REQUIRE(!std::filesystem::exists(xlsx_cancel));

        // Reader cancel mid-stream
        const std::string xlsx_sc = (base_dir / "single_col_shared.xlsx").string();
        openxml_str_t rpath = sv(xlsx_sc);
        openxml_cancel_t* rcancel{};
        REQUIRE(openxml_cancel_create(env, &rcancel) == OPENXML_OK);
        openxml_sheet_stream_reader_t* reader{};
        REQUIRE(openxml_sheet_stream_reader_open(env, &rpath, nullptr, rcancel, &reader) == OPENXML_OK);
        openxml_sheet_stream_row_t row{};
        uint32_t step = 0;
        openxml_sheet_stream_row_init(&row);
        const int32_t first_rc = openxml_sheet_stream_reader_next_row(reader, &step, &row, rcancel);
        REQUIRE(openxml_stream_is_row(first_rc, step));
        REQUIRE(openxml_cancel_request(rcancel) == OPENXML_OK);
        openxml_sheet_stream_row_init(&row);
        const int32_t rrc = openxml_sheet_stream_reader_next_row(reader, &step, &row, rcancel);
        REQUIRE(openxml_stream_is_cancelled(rrc));
        openxml_sheet_stream_reader_release(reader);
        openxml_cancel_release(rcancel);
        openxml_cancel_release(cancel);
    }

    // -----------------------------------------------------------------------
    // 5. Writer ZIP / row limit exceeded leaves zero target file
    // -----------------------------------------------------------------------
    {
        const std::string xlsx_zfail = (base_dir / "zip_limit_fail.xlsx").string();
        openxml_str_t path = sv(xlsx_zfail);
        openxml_sheet_stream_writer_options_t wopts{};
        openxml_sheet_stream_writer_options_init(&wopts);
        openxml_sheet_stream_writer_set_compression_level(&wopts, 0); // Store for deterministic byte growth
        openxml_sheet_stream_writer_set_limits(&wopts, 4096u, 0u, 0u, 0u);
        openxml_sheet_stream_writer_t* writer{};
        REQUIRE(openxml_sheet_stream_writer_create(env, &path, &wopts, nullptr, &writer) == OPENXML_OK);
        openxml_str_t sname = sv("Limit");
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(writer, &sname, nullptr) == OPENXML_OK);
        std::string chunk(512, 'Z');
        int32_t rc = OPENXML_OK;
        for (uint32_t i = 0; i < 30u && rc == OPENXML_OK; ++i) {
            openxml_cell_value_t cell = cell_text(chunk);
            rc = openxml_sheet_stream_writer_write_row(writer, &cell, 1u, nullptr);
        }
        if (rc == OPENXML_OK) rc = openxml_sheet_stream_writer_end_sheet(writer, nullptr);
        REQUIRE(openxml_stream_is_limit_exceeded(rc));
        openxml_sheet_stream_writer_release(writer);
        REQUIRE(!std::filesystem::exists(xlsx_zfail));
    }

    // -----------------------------------------------------------------------
    // 6. Parse failure distinction: corrupt ZIP vs corrupt worksheet XML
    // -----------------------------------------------------------------------
    {
        const auto bad_zip = base_dir / "truncated.xlsx";
        {
            std::ofstream ofs(bad_zip, std::ios::binary);
            ofs << "PK\x03\x04not_a_real_zip_archive";
        }
        const std::string bad_zip_str = bad_zip.string();
        openxml_str_t p1 = sv(bad_zip_str);
        openxml_sheet_stream_reader_t* reader{};
        const int32_t rc1 = openxml_sheet_stream_reader_open(env, &p1, nullptr, nullptr, &reader);
        REQUIRE(openxml_stream_is_parse_failure(rc1) && rc1 == OPENXML_ERR_MALFORMED_ARCHIVE && reader == nullptr);

        const auto bad_xml = base_dir / "corrupt_xml.xlsx";
        write_corrupt_xml_xlsx(bad_xml);
        const std::string bad_xml_str = bad_xml.string();
        openxml_str_t p2 = sv(bad_xml_str);
        REQUIRE(openxml_sheet_stream_reader_open(env, &p2, nullptr, nullptr, &reader) == OPENXML_OK);
        openxml_sheet_stream_row_t row{};
        openxml_sheet_stream_row_init(&row);
        uint32_t step = 0;
        const int32_t rc2 = openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr);
        REQUIRE(openxml_stream_is_parse_failure(rc2) && rc2 == OPENXML_ERR_INVALID_UTF8_OR_XML);
        openxml_sheet_stream_reader_release(reader);
    }

    // -----------------------------------------------------------------------
    // 7. Overlapping stream writers with shared spill temp_dir stay isolated.
    // -----------------------------------------------------------------------
    {
        const auto spill_dir = base_dir / "shared_spill";
        std::filesystem::create_directories(spill_dir);
        const std::string spill_dir_str = spill_dir.string();
        const std::string p1_str = (base_dir / "overlap_a.xlsx").string();
        const std::string p2_str = (base_dir / "overlap_b.xlsx").string();
        openxml_str_t p1 = sv(p1_str);
        openxml_str_t p2 = sv(p2_str);

        openxml_sheet_stream_writer_options_t wopts{};
        openxml_sheet_stream_writer_options_init(&wopts);
        openxml_sheet_stream_writer_set_spill(&wopts, sv(spill_dir_str), 16u, 1024u * 1024u);

        openxml_sheet_stream_writer_t* w1{};
        openxml_sheet_stream_writer_t* w2{};
        REQUIRE(openxml_sheet_stream_writer_create(env, &p1, &wopts, nullptr, &w1) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_create(env, &p2, &wopts, nullptr, &w2) == OPENXML_OK);

        openxml_str_t sname = sv("Shared");
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(w1, &sname, nullptr) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(w2, &sname, nullptr) == OPENXML_OK);

        openxml_cell_value_t r1[1] = {cell_text("writer_one_long_string_to_trigger_spill_0001")};
        openxml_cell_value_t r2[1] = {cell_text("writer_two_long_string_to_trigger_spill_0002")};
        REQUIRE(openxml_sheet_stream_writer_write_row(w1, r1, 1u, nullptr) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_write_row(w2, r2, 1u, nullptr) == OPENXML_OK);

        // Abort w1; w2 must remain completely intact and finish cleanly.
        openxml_sheet_stream_writer_release(w1);
        REQUIRE(!std::filesystem::exists(p1_str));

        REQUIRE(openxml_sheet_stream_writer_end_sheet(w2, nullptr) == OPENXML_OK);
        openxml_sheet_stream_stats_t ws2{};
        openxml_sheet_stream_stats_init(&ws2);
        REQUIRE(openxml_sheet_stream_writer_finish(w2, &ws2, nullptr) == OPENXML_OK);
        openxml_sheet_stream_writer_release(w2);

        openxml_sheet_stream_reader_t* rd{};
        REQUIRE(openxml_sheet_stream_reader_open(env, &p2, nullptr, nullptr, &rd) == OPENXML_OK);
        openxml_sheet_stream_row_t rv{};
        openxml_sheet_stream_row_init(&rv);
        uint32_t st = 0;
        REQUIRE(openxml_stream_is_row(openxml_sheet_stream_reader_next_row(rd, &st, &rv, nullptr), st));
        REQUIRE(rv.cells.len == 1u);
        const auto* c = static_cast<const openxml_sheet_stream_cell_t*>(rv.cells.ptr);
        REQUIRE(c->kind == OPENXML_CELL_VALUE_KIND_TEXT);
        REQUIRE(to_str(c->text) == "writer_two_long_string_to_trigger_spill_0002");
        openxml_sheet_stream_reader_release(rd);
    }

    // -----------------------------------------------------------------------
    // 8. UTF-8 code-point sheet name limits, quotes, and case-insensitive dedup without abort.
    // -----------------------------------------------------------------------
    {
        const std::string p_str = (base_dir / "sheet_names.xlsx").string();
        openxml_str_t path = sv(p_str);
        openxml_sheet_stream_writer_t* w{};
        REQUIRE(openxml_sheet_stream_writer_create(env, &path, nullptr, nullptr, &w) == OPENXML_OK);

        std::string cjk11, cjk31, cjk32;
        for (int i = 0; i < 11; ++i) cjk11 += "表";
        for (int i = 0; i < 31; ++i) cjk31 += "字";
        for (int i = 0; i < 32; ++i) cjk32 += "超";

        openxml_str_t s_cjk11 = sv(cjk11);
        openxml_str_t s_cjk31 = sv(cjk31);
        openxml_str_t s_cjk32 = sv(cjk32);
        openxml_str_t s_q1 = sv("'Bad");
        openxml_str_t s_q2 = sv("Bad'");
        openxml_str_t s_data = sv("Data");
        openxml_str_t s_dup = sv("data");
        openxml_str_t s_retry = sv("Data2");

        // 11 CJK chars (33 UTF-8 bytes) and 31 CJK chars are valid
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &s_cjk11, nullptr) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_end_sheet(w, nullptr) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &s_cjk31, nullptr) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_end_sheet(w, nullptr) == OPENXML_OK);
        // 32 CJK chars and leading/trailing quotes are rejected without aborting
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &s_cjk32, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &s_q1, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &s_q2, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
        // Duplicate case-insensitive sheet name rejected with TX_CONFLICT and retryable on same cursor
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &s_data, nullptr) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_end_sheet(w, nullptr) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &s_dup, nullptr) == OPENXML_ERR_TX_CONFLICT);
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &s_retry, nullptr) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_end_sheet(w, nullptr) == OPENXML_OK);

        openxml_sheet_stream_stats_t ws{};
        openxml_sheet_stream_stats_init(&ws);
        REQUIRE(openxml_sheet_stream_writer_finish(w, &ws, nullptr) == OPENXML_OK);
        REQUIRE(ws.sheet_count == 4u);
        openxml_sheet_stream_writer_release(w);
    }

    // -----------------------------------------------------------------------
    // 9. Formula precedence over bool/error/str caches & ISO date t="d".
    // -----------------------------------------------------------------------
    {
        const auto mixed_path = base_dir / "formula_and_date.xlsx";
        auto crc32_simple = [](const std::string& s) -> uint32_t {
            uint32_t crc = 0xFFFFFFFFu;
            for (unsigned char b : s) {
                crc ^= b;
                for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
            }
            return ~crc;
        };
        struct Entry { std::string name, data; uint32_t offset{}, crc{}; };
        std::vector<Entry> entries = {
            {"xl/workbook.xml",
             "<?xml version=\"1.0\" encoding=\"UTF-8\"?><workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><sheets><sheet name=\"Mix\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>"},
            {"xl/_rels/workbook.xml.rels",
             "<?xml version=\"1.0\" encoding=\"UTF-8\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/></Relationships>"},
            {"xl/worksheets/sheet1.xml",
             "<?xml version=\"1.0\" encoding=\"UTF-8\"?><worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData>"
             "<row r=\"1\">"
             "<c r=\"A1\" t=\"b\"><f>1=1</f><v>1</v></c>"
             "<c r=\"B1\" t=\"e\"><f>1/0</f><v>#DIV/0!</v></c>"
             "<c r=\"C1\"><f>2+3</f><v>5</v></c>"
             "<c r=\"D1\" t=\"str\"><f>\"hi\"</f><v>hi</v></c>"
             "</row>"
             "<row r=\"2\">"
             "<c r=\"A2\" t=\"d\"><v>2024-02-29T00:00:00</v></c>"
             "<c r=\"B2\"><v>0</v></c>"
             "<c r=\"C2\"><v>45351</v></c>"
             "</row>"
             "</sheetData></worksheet>"},
        };
        std::string z;
        auto put16 = [&](uint16_t v) { z.push_back(static_cast<char>(v & 0xFFu)); z.push_back(static_cast<char>((v >> 8) & 0xFFu)); };
        auto put32 = [&](uint32_t v) { for (int s = 0; s < 32; s += 8) z.push_back(static_cast<char>((v >> s) & 0xFFu)); };
        for (auto& e : entries) {
            e.offset = static_cast<uint32_t>(z.size());
            e.crc = crc32_simple(e.data);
            put32(0x04034b50u); put16(20u); put16(0u); put16(0u); put16(0u); put16(0u);
            put32(e.crc); put32(static_cast<uint32_t>(e.data.size())); put32(static_cast<uint32_t>(e.data.size()));
            put16(static_cast<uint16_t>(e.name.size())); put16(0u);
            z.append(e.name); z.append(e.data);
        }
        const uint32_t cd_off = static_cast<uint32_t>(z.size());
        for (const auto& e : entries) {
            put32(0x02014b50u); put16(20u); put16(20u); put16(0u); put16(0u); put16(0u); put16(0u);
            put32(e.crc); put32(static_cast<uint32_t>(e.data.size())); put32(static_cast<uint32_t>(e.data.size()));
            put16(static_cast<uint16_t>(e.name.size())); put16(0u); put16(0u); put16(0u); put16(0u); put32(0u);
            put32(e.offset); z.append(e.name);
        }
        const uint32_t cd_sz = static_cast<uint32_t>(z.size()) - cd_off;
        put32(0x06054b50u); put16(0u); put16(0u);
        put16(static_cast<uint16_t>(entries.size())); put16(static_cast<uint16_t>(entries.size()));
        put32(cd_sz); put32(cd_off); put16(0u);
        {
            std::ofstream ofs(mixed_path, std::ios::binary);
            ofs.write(z.data(), static_cast<std::streamsize>(z.size()));
        }

        const std::string mp = mixed_path.string();
        openxml_str_t p = sv(mp);
        openxml_sheet_stream_reader_t* rd{};
        REQUIRE(openxml_sheet_stream_reader_open(env, &p, nullptr, nullptr, &rd) == OPENXML_OK);

        openxml_sheet_stream_row_t row{};
        uint32_t st = 0;
        openxml_sheet_stream_row_init(&row);
        REQUIRE(openxml_stream_is_row(openxml_sheet_stream_reader_next_row(rd, &st, &row, nullptr), st));
        REQUIRE(row.cells.len == 4u);
        const auto* c0 = static_cast<const openxml_sheet_stream_cell_t*>(row.cells.ptr);
        REQUIRE(c0[0].kind == OPENXML_CELL_VALUE_KIND_FORMULA && to_str(c0[0].text) == "1=1" && c0[0].bool_value == 1u);
        REQUIRE(c0[1].kind == OPENXML_CELL_VALUE_KIND_FORMULA && to_str(c0[1].text) == "1/0" && c0[1].error_code == OPENXML_SHEET_ERROR_CODE_DIV_ZERO);
        REQUIRE(c0[2].kind == OPENXML_CELL_VALUE_KIND_FORMULA && to_str(c0[2].text) == "2+3" && c0[2].number_value == 5.0);
        REQUIRE(c0[3].kind == OPENXML_CELL_VALUE_KIND_FORMULA && to_str(c0[3].text) == "\"hi\"");

        openxml_sheet_stream_row_init(&row);
        REQUIRE(openxml_stream_is_row(openxml_sheet_stream_reader_next_row(rd, &st, &row, nullptr), st));
        REQUIRE(row.cells.len == 3u);
        const auto* c1 = static_cast<const openxml_sheet_stream_cell_t*>(row.cells.ptr);
        REQUIRE(c1[0].kind == OPENXML_CELL_VALUE_KIND_TEXT && to_str(c1[0].text) == "2024-02-29T00:00:00");
        REQUIRE(c1[1].kind == OPENXML_CELL_VALUE_KIND_NUMBER && c1[1].number_value == 0.0);
        REQUIRE(c1[2].kind == OPENXML_CELL_VALUE_KIND_NUMBER && c1[2].number_value == 45351.0);
        openxml_sheet_stream_reader_release(rd);
    }

    // -----------------------------------------------------------------------
    // 10. Pre-existing target file preservation across allocation, create,
    //     cancel, and publish failures (temp ZIP and default-dir spill paths).
    // -----------------------------------------------------------------------
    {
        const auto preserve_dir = base_dir / "target_preservation";
        std::filesystem::create_directories(preserve_dir, ec);
        REQUIRE(!ec);

        auto read_all_bytes = [](const std::filesystem::path& p) -> std::string {
            std::ifstream ifs(p, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>());
        };
        auto has_temp_artifacts = [](const std::filesystem::path& dir) -> bool {
            std::error_code lec;
            for (const auto& entry : std::filesystem::directory_iterator(dir, lec)) {
                const auto name = entry.path().filename().string();
                if (name.find(".oxstream.") != std::string::npos || name.find("oxsst_") != std::string::npos) {
                    return true;
                }
            }
            return static_cast<bool>(lec);
        };
        auto make_env_with_staging = [](uint64_t staging_limit) -> openxml_env_t* {
            openxml_env_options_t opts{};
            opts.hdr.struct_size = sizeof(opts);
            opts.present_bits[0] = UINT64_C(1) << OPENXML_BUDGET_STAGING;
            opts.staging = staging_limit;
            openxml_env_t* e{};
            if (openxml_env_create(&opts, &e) != OPENXML_OK) return nullptr;
            return e;
        };

        const std::string dir_str = preserve_dir.string();
        const std::size_t pad_len = dir_str.size() < 160u ? (160u - dir_str.size()) : 16u;
        const std::string target_name = "keep_" + std::string(pad_len, 't') + ".xlsx";
        const auto target_path = preserve_dir / target_name;
        const auto sibling_path = preserve_dir / "sibling_keep.bin";
        const std::string sentinel = "ORIGINAL_TARGET_BYTES_DO_NOT_DELETE_0123456789ABCDEF";
        const std::string sibling_bytes = "UNRELATED_SIBLING_BYTES";
        {
            std::ofstream ofs(target_path, std::ios::binary);
            ofs.write(sentinel.data(), static_cast<std::streamsize>(sentinel.size()));
        }
        {
            std::ofstream ofs(sibling_path, std::ios::binary);
            ofs.write(sibling_bytes.data(), static_cast<std::streamsize>(sibling_bytes.size()));
        }

        const std::string target_str = target_path.string();
        openxml_str_t target_ox = sv(target_str);

        // 10a. Sweep staging budget through writer creation so every intermediate
        // path allocation fails cleanly without deleting the target or leaking temps.
        uint64_t open_threshold = 0;
        for (uint64_t lim = 0; lim <= 512u * 1024u; lim += 4096u) {
            openxml_env_t* lenv = make_env_with_staging(lim);
            REQUIRE(lenv != nullptr);
            openxml_sheet_stream_writer_t* w{};
            const int32_t rc = openxml_sheet_stream_writer_create(lenv, &target_ox, nullptr, nullptr, &w);
            if (rc == OPENXML_OK) {
                REQUIRE(w != nullptr);
                openxml_sheet_stream_writer_release(w);
                open_threshold = lim;
                REQUIRE(openxml_env_destroy(lenv) == OPENXML_OK);
                break;
            }
            REQUIRE(rc == OPENXML_ERR_BUDGET_EXCEEDED && w == nullptr);
            uint64_t used = 0, cap = 0;
            REQUIRE(openxml_env_budget(lenv, OPENXML_BUDGET_STAGING, &used, &cap) == OPENXML_OK && used == 0u);
            REQUIRE(openxml_env_destroy(lenv) == OPENXML_OK);
            REQUIRE(read_all_bytes(target_path) == sentinel);
            REQUIRE(read_all_bytes(sibling_path) == sibling_bytes);
            REQUIRE(!has_temp_artifacts(preserve_dir));
        }
        REQUIRE(open_threshold > 0u);
        const uint64_t fine_lo = open_threshold > 4096u ? open_threshold - 4096u : 0u;
        const uint64_t fine_hi = open_threshold + 4096u;
        for (uint64_t lim = fine_lo; lim <= fine_hi; lim += 16u) {
            openxml_env_t* lenv = make_env_with_staging(lim);
            REQUIRE(lenv != nullptr);
            openxml_sheet_stream_writer_t* w{};
            const int32_t rc = openxml_sheet_stream_writer_create(lenv, &target_ox, nullptr, nullptr, &w);
            if (rc == OPENXML_OK) {
                REQUIRE(w != nullptr);
                openxml_sheet_stream_writer_release(w);
            } else {
                REQUIRE(rc == OPENXML_ERR_BUDGET_EXCEEDED && w == nullptr);
                uint64_t used = 0, cap = 0;
                REQUIRE(openxml_env_budget(lenv, OPENXML_BUDGET_STAGING, &used, &cap) == OPENXML_OK && used == 0u);
            }
            REQUIRE(openxml_env_destroy(lenv) == OPENXML_OK);
            REQUIRE(read_all_bytes(target_path) == sentinel);
            REQUIRE(read_all_bytes(sibling_path) == sibling_bytes);
            REQUIRE(!has_temp_artifacts(preserve_dir));
        }

        // 10b. Sweep staging budget across default-directory spill file creation.
        openxml_sheet_stream_writer_options_t spill_opts{};
        openxml_sheet_stream_writer_options_init(&spill_opts);
        openxml_sheet_stream_writer_set_spill(&spill_opts, sv(""), 16u, 1024u * 1024u);
        uint64_t base_used = 0;
        {
            openxml_sheet_stream_writer_t* w{};
            REQUIRE(openxml_sheet_stream_writer_create(env, &target_ox, &spill_opts, nullptr, &w) == OPENXML_OK);
            openxml_str_t sname = sv("Spill");
            REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &sname, nullptr) == OPENXML_OK);
            uint64_t cap = 0;
            REQUIRE(openxml_env_budget(env, OPENXML_BUDGET_STAGING, &base_used, &cap) == OPENXML_OK);
            openxml_sheet_stream_writer_release(w);
            REQUIRE(read_all_bytes(target_path) == sentinel);
            REQUIRE(!has_temp_artifacts(preserve_dir));
        }
        bool saw_spill_success = false;
        for (uint64_t lim = base_used; lim <= base_used + 8192u; lim += 16u) {
            openxml_env_t* lenv = make_env_with_staging(lim);
            REQUIRE(lenv != nullptr);
            openxml_sheet_stream_writer_t* w{};
            int32_t rc = openxml_sheet_stream_writer_create(lenv, &target_ox, &spill_opts, nullptr, &w);
            if (rc == OPENXML_OK) {
                openxml_str_t sname = sv("Spill");
                rc = openxml_sheet_stream_writer_begin_sheet(w, &sname, nullptr);
                if (rc == OPENXML_OK) {
                    openxml_cell_value_t cell = cell_text("spill_value_for_target_preservation_check");
                    rc = openxml_sheet_stream_writer_write_row(w, &cell, 1u, nullptr);
                    if (rc == OPENXML_OK) saw_spill_success = true;
                }
                openxml_sheet_stream_writer_release(w);
            }
            REQUIRE(openxml_env_destroy(lenv) == OPENXML_OK);
            REQUIRE(read_all_bytes(target_path) == sentinel);
            REQUIRE(read_all_bytes(sibling_path) == sibling_bytes);
            REQUIRE(!has_temp_artifacts(preserve_dir));
        }
        REQUIRE(saw_spill_success);

        // 10c. Missing directory create failure, cancel before finish, publish failure,
        // and abort while staging budget is exhausted.
        {
            const std::string missing_parent = (preserve_dir / "no_such_dir" / "out.xlsx").string();
            openxml_str_t mp = sv(missing_parent);
            openxml_sheet_stream_writer_t* w{};
            REQUIRE(openxml_sheet_stream_writer_create(env, &mp, nullptr, nullptr, &w) != OPENXML_OK && !w);
            REQUIRE(!has_temp_artifacts(preserve_dir));
        }
        {
            openxml_cancel_t* cancel{};
            REQUIRE(openxml_cancel_create(env, &cancel) == OPENXML_OK);
            openxml_sheet_stream_writer_t* w{};
            REQUIRE(openxml_sheet_stream_writer_create(env, &target_ox, nullptr, cancel, &w) == OPENXML_OK);
            openxml_str_t sname = sv("S1");
            REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &sname, cancel) == OPENXML_OK);
            openxml_cell_value_t cell = cell_num(1.0);
            REQUIRE(openxml_sheet_stream_writer_write_row(w, &cell, 1u, cancel) == OPENXML_OK);
            REQUIRE(openxml_sheet_stream_writer_end_sheet(w, cancel) == OPENXML_OK);
            REQUIRE(openxml_cancel_request(cancel) == OPENXML_OK);
            REQUIRE(openxml_stream_is_cancelled(openxml_sheet_stream_writer_finish(w, nullptr, cancel)));
            openxml_sheet_stream_writer_release(w);
            openxml_cancel_release(cancel);
            REQUIRE(read_all_bytes(target_path) == sentinel);
            REQUIRE(!has_temp_artifacts(preserve_dir));
        }
        {
            const auto occupied_dir = preserve_dir / "occupied_dir.xlsx";
            std::filesystem::create_directories(occupied_dir, ec);
            REQUIRE(!ec);
            const auto inner_keep = occupied_dir / "keep.txt";
            const std::string inner_data = "KEEP_DIR_CONTENT";
            {
                std::ofstream ofs(inner_keep, std::ios::binary);
                ofs.write(inner_data.data(), static_cast<std::streamsize>(inner_data.size()));
            }
            const std::string occ_str = occupied_dir.string();
            openxml_str_t occ_ox = sv(occ_str);
            openxml_sheet_stream_writer_t* w{};
            REQUIRE(openxml_sheet_stream_writer_create(env, &occ_ox, nullptr, nullptr, &w) == OPENXML_OK);
            openxml_str_t sname = sv("S1");
            REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &sname, nullptr) == OPENXML_OK);
            openxml_cell_value_t cell = cell_num(2.0);
            REQUIRE(openxml_sheet_stream_writer_write_row(w, &cell, 1u, nullptr) == OPENXML_OK);
            REQUIRE(openxml_sheet_stream_writer_end_sheet(w, nullptr) == OPENXML_OK);
            REQUIRE(openxml_sheet_stream_writer_finish(w, nullptr, nullptr) == OPENXML_ERR_MALFORMED_ARCHIVE);
            openxml_sheet_stream_writer_release(w);
            REQUIRE(read_all_bytes(inner_keep) == inner_data);
            REQUIRE(!has_temp_artifacts(preserve_dir));
        }
        {
            openxml_env_t* lenv = make_env_with_staging(open_threshold + 16384u);
            REQUIRE(lenv != nullptr);
            openxml_sheet_stream_writer_t* w{};
            REQUIRE(openxml_sheet_stream_writer_create(lenv, &target_ox, nullptr, nullptr, &w) == OPENXML_OK);
            openxml_str_t sname = sv("S1");
            if (openxml_sheet_stream_writer_begin_sheet(w, &sname, nullptr) == OPENXML_OK) {
                std::string big(128u * 1024u, 'B');
                openxml_cell_value_t cell = cell_text(big);
                REQUIRE(openxml_sheet_stream_writer_write_row(w, &cell, 1u, nullptr) == OPENXML_ERR_BUDGET_EXCEEDED);
            }
            openxml_sheet_stream_writer_release(w);
            REQUIRE(openxml_env_destroy(lenv) == OPENXML_OK);
            REQUIRE(read_all_bytes(target_path) == sentinel);
            REQUIRE(!has_temp_artifacts(preserve_dir));
        }
        // A bad stats destination must neither publish nor consume the writer.
        {
            openxml_sheet_stream_writer_t* w{};
            REQUIRE(openxml_sheet_stream_writer_create(env, &target_ox, nullptr, nullptr, &w) == OPENXML_OK);
            openxml_str_t name = sv("S1");
            REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &name, nullptr) == OPENXML_OK);
            openxml_cell_value_t cell = cell_num(42);
            REQUIRE(openxml_sheet_stream_writer_write_row(w, &cell, 1u, nullptr) == OPENXML_OK);
            REQUIRE(openxml_sheet_stream_writer_end_sheet(w, nullptr) == OPENXML_OK);
            openxml_sheet_stream_stats_t stats{};
            openxml_sheet_stream_stats_init(&stats);
            stats.hdr.struct_size = sizeof(openxml_hdr_t);
            REQUIRE(openxml_sheet_stream_writer_finish(w, &stats, nullptr) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
            REQUIRE(read_all_bytes(target_path) == sentinel);
            openxml_sheet_stream_stats_init(&stats);
            stats.hdr.flags = 1;
            REQUIRE(openxml_sheet_stream_writer_finish(w, &stats, nullptr) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
            openxml_sheet_stream_stats_init(&stats);
            stats.hdr.abi_minor = OPENXML_ABI_MINOR + 1;
            REQUIRE(openxml_sheet_stream_writer_finish(w, &stats, nullptr) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
            openxml_sheet_stream_stats_init(&stats);
            stats.present_bits[0] = UINT64_C(1) << 63;
            REQUIRE(openxml_sheet_stream_writer_finish(w, &stats, nullptr) == OPENXML_ERR_UNSUPPORTED_REQUIRED);
            REQUIRE(read_all_bytes(target_path) == sentinel);
            openxml_sheet_stream_stats_init(&stats);
            stats.hdr.struct_size = offsetof(openxml_sheet_stream_stats_t, cells_processed);
            stats.cells_processed = 77;
            REQUIRE(openxml_sheet_stream_writer_finish(w, &stats, nullptr) == OPENXML_OK);
            REQUIRE(stats.present_bits[0] == 1 && stats.rows_processed == 1 && stats.cells_processed == 77);
            openxml_sheet_stream_writer_release(w);
            REQUIRE(read_all_bytes(target_path).starts_with("PK"));
            REQUIRE(read_all_bytes(sibling_path) == sibling_bytes);
            REQUIRE(!has_temp_artifacts(preserve_dir));
        }
    }

    // -----------------------------------------------------------------------
    // 11. Owned spill temp_dir outlives caller buffer destroyed after create.
    // -----------------------------------------------------------------------
    {
        const auto owned_spill_dir = base_dir / "owned_spill_dir";
        const auto decoy_spill_dir = base_dir / "decoy_spill_dir";
        std::filesystem::create_directories(owned_spill_dir, ec);
        REQUIRE(!ec);
        std::filesystem::create_directories(decoy_spill_dir, ec);
        REQUIRE(!ec);

        const std::string out_path_str = (base_dir / "owned_spill.xlsx").string();
        openxml_str_t out_ox = sv(out_path_str);
        openxml_sheet_stream_writer_t* w{};
        {
            std::string dir_buf = owned_spill_dir.string();
            openxml_sheet_stream_writer_options_t wopts{};
            openxml_sheet_stream_writer_options_init(&wopts);
            openxml_sheet_stream_writer_set_spill(&wopts, sv(dir_buf), 16u, 1024u * 1024u);
            REQUIRE(openxml_sheet_stream_writer_create(env, &out_ox, &wopts, nullptr, &w) == OPENXML_OK);
            // Overwrite caller buffer before destroying it.
            dir_buf.assign(dir_buf.size(), 'Z');
        }

        openxml_str_t sname = sv("Owned");
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &sname, nullptr) == OPENXML_OK);
        openxml_cell_value_t cell = cell_text("value_spilled_into_owned_temp_dir_0001");
        REQUIRE(openxml_sheet_stream_writer_write_row(w, &cell, 1u, nullptr) == OPENXML_OK);

        // Verify spill file was created only inside owned_spill_dir.
        bool saw_spill_file = false;
        for (const auto& entry : std::filesystem::directory_iterator(owned_spill_dir, ec)) {
            if (entry.path().filename().string().find("oxsst_") != std::string::npos) saw_spill_file = true;
        }
        REQUIRE(!ec && saw_spill_file);
        bool decoy_has_spill = false;
        for (const auto& entry : std::filesystem::directory_iterator(decoy_spill_dir, ec)) {
            if (entry.path().filename().string().find("oxsst_") != std::string::npos) decoy_has_spill = true;
        }
        REQUIRE(!ec && !decoy_has_spill);

        REQUIRE(openxml_sheet_stream_writer_end_sheet(w, nullptr) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_finish(w, nullptr, nullptr) == OPENXML_OK);
        openxml_sheet_stream_writer_release(w);

        openxml_sheet_stream_reader_t* rd{};
        REQUIRE(openxml_sheet_stream_reader_open(env, &out_ox, nullptr, nullptr, &rd) == OPENXML_OK);
        openxml_sheet_stream_row_t row{};
        openxml_sheet_stream_row_init(&row);
        uint32_t st = 0;
        REQUIRE(openxml_stream_is_row(openxml_sheet_stream_reader_next_row(rd, &st, &row, nullptr), st));
        const auto* c = static_cast<const openxml_sheet_stream_cell_t*>(row.cells.ptr);
        REQUIRE(c && c->kind == OPENXML_CELL_VALUE_KIND_TEXT &&
                to_str(c->text) == "value_spilled_into_owned_temp_dir_0001");
        openxml_sheet_stream_reader_release(rd);
    }

    // -----------------------------------------------------------------------
    // 12. Namespace-aware streaming reader, foreign elements/attrs ignored,
    //     strict A1 cell references, implicit columns, and >64 KiB boundary.
    // -----------------------------------------------------------------------
    {
        auto write_stored_xlsx = [](const std::filesystem::path& path,
                                    const std::vector<std::pair<std::string, std::string>>& items) {
            auto crc32_fn = [](const std::string& s) -> uint32_t {
                uint32_t crc = 0xFFFFFFFFu;
                for (unsigned char b : s) {
                    crc ^= b;
                    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
                }
                return ~crc;
            };
            std::string z;
            std::vector<uint32_t> offsets;
            std::vector<uint32_t> crcs;
            auto put16 = [&](uint16_t v) { z.push_back(char(v & 0xFFu)); z.push_back(char((v >> 8) & 0xFFu)); };
            auto put32 = [&](uint32_t v) { for (int s = 0; s < 32; s += 8) z.push_back(char((v >> s) & 0xFFu)); };
            for (const auto& [name, data] : items) {
                offsets.push_back(static_cast<uint32_t>(z.size()));
                const uint32_t crc = crc32_fn(data);
                crcs.push_back(crc);
                put32(0x04034b50u); put16(20u); put16(0u); put16(0u); put16(0u); put16(0u);
                put32(crc); put32(uint32_t(data.size())); put32(uint32_t(data.size()));
                put16(uint16_t(name.size())); put16(0u);
                z.append(name); z.append(data);
            }
            const uint32_t cd_off = static_cast<uint32_t>(z.size());
            for (size_t i = 0; i < items.size(); ++i) {
                const auto& [name, data] = items[i];
                put32(0x02014b50u); put16(20u); put16(20u); put16(0u); put16(0u); put16(0u); put16(0u);
                put32(crcs[i]); put32(uint32_t(data.size())); put32(uint32_t(data.size()));
                put16(uint16_t(name.size())); put16(0u); put16(0u); put16(0u); put16(0u); put32(0u);
                put32(offsets[i]); z.append(name);
            }
            const uint32_t cd_sz = static_cast<uint32_t>(z.size()) - cd_off;
            put32(0x06054b50u); put16(0u); put16(0u);
            put16(uint16_t(items.size())); put16(uint16_t(items.size()));
            put32(cd_sz); put32(cd_off); put16(0u);
            std::ofstream ofs(path, std::ios::binary);
            ofs.write(z.data(), static_cast<std::streamsize>(z.size()));
        };

        using Rows = std::vector<std::pair<uint32_t, std::vector<std::pair<uint32_t, std::string>>>>;
        auto read_all_rows = [&](const std::filesystem::path& path, Rows& rows_out,
                                 const openxml_sheet_stream_reader_options_t* opts = nullptr) -> int32_t {
            rows_out.clear();
            const std::string ps = path.string();
            openxml_str_t p = sv(ps);
            openxml_sheet_stream_reader_t* rd{};
            int32_t rc = openxml_sheet_stream_reader_open(env, &p, opts, nullptr, &rd);
            if (rc != OPENXML_OK) return rc;
            for (;;) {
                openxml_sheet_stream_row_t row{};
                openxml_sheet_stream_row_init(&row);
                uint32_t st = 0;
                rc = openxml_sheet_stream_reader_next_row(rd, &st, &row, nullptr);
                if (rc != OPENXML_OK) break;
                if (openxml_stream_is_eof(rc, st)) { rc = OPENXML_OK; break; }
                std::vector<std::pair<uint32_t, std::string>> cells;
                const auto* cs = static_cast<const openxml_sheet_stream_cell_t*>(row.cells.ptr);
                for (uint32_t i = 0; i < row.cells.len; ++i) {
                    if (cs[i].kind == OPENXML_CELL_VALUE_KIND_NUMBER) {
                        cells.push_back({cs[i].cell_col0, std::to_string(static_cast<long long>(cs[i].number_value))});
                    } else if (cs[i].kind == OPENXML_CELL_VALUE_KIND_TEXT) {
                        cells.push_back({cs[i].cell_col0, std::string(to_str(cs[i].text))});
                    } else if (cs[i].kind == OPENXML_CELL_VALUE_KIND_FORMULA) {
                        cells.push_back({cs[i].cell_col0, "=" + std::string(to_str(cs[i].text))});
                    } else {
                        cells.push_back({cs[i].cell_col0, "<unexpected kind>"});
                    }
                }
                rows_out.push_back({row.index_row0, std::move(cells)});
            }
            openxml_sheet_stream_reader_release(rd);
            return rc;
        };

        const std::string wb_trans =
            R"(<?xml version="1.0" encoding="UTF-8"?><workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets><sheet name="S" sheetId="1" r:id="rId1"/></sheets></workbook>)";
        const std::string rels_trans =
            R"(<?xml version="1.0" encoding="UTF-8"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/></Relationships>)";

        const std::string ns = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
        const std::string ws_head = "<worksheet xmlns=\"" + ns + "\"><sheetData>";
        const std::string ws_tail = "</sheetData></worksheet>";
        const auto fixture = base_dir / "reader_parity.xlsx";
        auto write_fixture = [&](const std::string& ws, const std::string& sst) {
            write_stored_xlsx(fixture, {{"xl/workbook.xml", wb_trans}, {"xl/_rels/workbook.xml.rels", rels_trans},
                                        {"xl/worksheets/sheet1.xml", ws}, {"xl/sharedStrings.xml", sst}});
        };
        const std::string sst_head = "<sst xmlns=\"" + ns + "\">";
        {
            const auto xml = ws_head + R"(<row><c><v>17</v></c></row><row><c t="s"><v>0</v></c></row>)"
                                      R"(<row><c><v>19</v></c></row>)" + ws_tail;
            write_fixture(xml, sst_head + "<si><t>unfinished");
            Rows rows;
            openxml_sheet_stream_reader_options_t opts{};
            openxml_sheet_stream_reader_options_init(&opts);
            for (uint32_t start : {0u, 2u}) {
                openxml_sheet_stream_reader_set_window(&opts, start, 1);
                REQUIRE(read_all_rows(fixture, rows, &opts) == OPENXML_OK);
                REQUIRE(rows.size() == 1 && rows[0].first == start && rows[0].second.size() == 1);
                REQUIRE(rows[0].second[0].second == (start ? "19" : "17"));
            }
            REQUIRE(read_all_rows(fixture, rows) == OPENXML_ERR_INVALID_UTF8_OR_XML);
            REQUIRE(rows.size() == 1);
            write_fixture(xml, sst_head + "</sst>");
            REQUIRE(read_all_rows(fixture, rows) == OPENXML_ERR_INVALID_UTF8_OR_XML);
            write_fixture(xml, sst_head + "<si><t>retained</t></si></sst>");
            openxml_sheet_stream_reader_set_window(&opts, 1, 1);
            const auto name = fixture.string();
            auto path = sv(name);
            openxml_sheet_stream_reader_t* reader{};
            REQUIRE(!openxml_sheet_stream_reader_open(env, &path, &opts, nullptr, &reader));
            openxml_sheet_stream_stats_t stats{};
            openxml_sheet_stream_stats_init(&stats);
            REQUIRE(!openxml_sheet_stream_reader_stats(reader, &stats) && !stats.shared_string_count);
            openxml_sheet_stream_row_t row{};
            openxml_sheet_stream_row_init(&row);
            uint32_t step{};
#ifdef OPENXML_HANDLE_PROBES
            ox::abi::probe::row_cell_limit = 0;
            const auto rc = openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr);
            ox::abi::probe::row_cell_limit = UINT32_MAX;
            REQUIRE(rc == OPENXML_ERR_BUDGET_EXCEEDED);
            REQUIRE(!openxml_sheet_stream_reader_stats(reader, &stats));
            REQUIRE(!stats.rows_processed && !stats.cells_processed);
            openxml_sheet_stream_row_init(&row);
#endif
            REQUIRE(!openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr));
            REQUIRE(row.index_row0 == 1 && row.cells.len == 1);
            REQUIRE(to_str(static_cast<const openxml_sheet_stream_cell_t*>(row.cells.ptr)[0].text) == "retained");
            REQUIRE(!openxml_sheet_stream_reader_stats(reader, &stats));
            REQUIRE(stats.rows_processed == 1 && stats.cells_processed == 1 && stats.shared_string_count == 1);
            openxml_sheet_stream_row_init(&row);
            REQUIRE(!openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr));
            REQUIRE(openxml_stream_is_eof(OPENXML_OK, step));
            openxml_sheet_stream_reader_release(reader);
        }
        {
            // A prefix can be introduced after a row was delivered. Rebinding
            // the default namespace on a single element must not leak to siblings.
            const std::string ws = ws_head + R"(<row><c><v>10</v></c></row>)" +
                "<s:row xmlns:s=\"" + ns + R"("><s:c t="s"><s:v>0</s:v></s:c>)"
                R"(<c t="s"><v>1</v></c><c><v xmlns="urn:other">999</v></c>)"
                R"(<c xmlns="urn:other"><v>666</v></c><c><v>40</v></c></s:row>)"
                R"(<row><c><v>50</v></c></row>)" + ws_tail;
            const std::string sst = sst_head + "<s:si xmlns:s=\"" + ns +
                R"("><s:t>one</s:t></s:si><si xmlns="urn:other"><t>skip</t></si>)"
                R"(<si><t xmlns="urn:other">ignore</t><t>two</t></si></sst>)";
            write_fixture(ws, sst);
            Rows mixed, prefixed;
            REQUIRE(read_all_rows(fixture, mixed) == OPENXML_OK);
            write_fixture("<s:worksheet xmlns:s=\"" + ns + R"("><s:sheetData><s:row><s:c><s:v>10</s:v></s:c></s:row>)"
                          R"(<s:row><s:c t="s"><s:v>0</s:v></s:c><s:c t="s"><s:v>1</s:v></s:c><s:c/>)"
                          R"(<s:c><s:v>40</s:v></s:c></s:row><s:row><s:c><s:v>50</s:v></s:c></s:row></s:sheetData></s:worksheet>)",
                          "<s:sst xmlns:s=\"" + ns + R"("><s:si><s:t>one</s:t></s:si><s:si><s:t>two</s:t></s:si></s:sst>)");
            REQUIRE(read_all_rows(fixture, prefixed) == OPENXML_OK);
            const Rows expected{{0, {{0, "10"}}}, {1, {{0, "one"}, {1, "two"}, {3, "40"}}}, {2, {{0, "50"}}}};
            REQUIRE(mixed == expected && mixed == prefixed);
            write_fixture("<worksheet xmlns=\"" + ns + R"("><sheetData xmlns="urn:other"><row/></sheetData></worksheet>)", sst);
            REQUIRE(read_all_rows(fixture, mixed) == OPENXML_OK && mixed.empty());
        }
        {
            // Shift each reference through the 64 KiB ZIP boundary. The SST
            // budget counts decoded UTF-8 bytes, including at an exact fit.
            openxml_sheet_stream_reader_options_t opts{};
            openxml_sheet_stream_reader_options_init(&opts);
            Rows rows;
            for (const auto& [encoded, decoded] : std::vector<std::pair<std::string, std::string>>{
                     {"&amp;", "&"}, {"&#65;", "A"}, {"&#x4E2D;", "\xe4\xb8\xad"}, {"&#x1f600;", "\xf0\x9f\x98\x80"}}) {
                openxml_sheet_stream_reader_set_limits(&opts, 0, 0, 0, decoded.size());
                for (size_t split = 1; split < encoded.size(); ++split) {
                    auto align = [&](const std::string& head, const std::string& tag) {
                        return head + std::string(65536 - head.size() - tag.size() - split, ' ') + tag + encoded;
                    };
                    const auto sst = align(sst_head, "<si><t>") + "</t></si></sst>";
                    for (bool formula : {false, true}) {
                        const auto ws = formula ? align(ws_head, "<row><c><f>") + "</f>" :
                            align(ws_head, R"(<row><c t="inlineStr"><is><t>)") + "</t></is>";
                        write_fixture(ws + R"(</c><c t="s"><v>0</v></c><c t="str"><v><![CDATA[&amp;]]></v></c></row>)" + ws_tail, sst);
                        const Rows expected{{0, {{0, (formula ? "=" : "") + decoded}, {1, decoded}, {2, "&amp;"}}}};
                        REQUIRE(read_all_rows(fixture, rows, &opts) == OPENXML_OK && rows == expected);
                    }
                }
            }
            openxml_sheet_stream_reader_set_limits(&opts, 0, 0, 0, 2);
            write_fixture(ws_head + R"(<row><c t="s"><v>0</v></c></row>)" + ws_tail, sst_head + "<si><t>&#x4E2D;</t></si></sst>");
            REQUIRE(read_all_rows(fixture, rows, &opts) == OPENXML_ERR_SECURITY_LIMIT);
            for (const char* bad : {"&am", "&#x110000;", "&unknown;", "&#0;", "&#xD800;"}) {
                write_fixture(ws_head + R"(<row><c t="str"><v>)" + bad + "</v></c></row>" + ws_tail, sst_head + "</sst>");
                REQUIRE(read_all_rows(fixture, rows) == OPENXML_ERR_INVALID_UTF8_OR_XML);
            }
        }
        // (a) Custom prefix s: with foreign-namespace <ext:c>, <ext:row>, and ext:r attribute ignored.
        {
            const auto p = base_dir / "ns_prefix_foreign.xlsx";
            write_stored_xlsx(p, {
                {"xl/workbook.xml", wb_trans},
                {"xl/_rels/workbook.xml.rels", rels_trans},
                {"xl/worksheets/sheet1.xml",
                 R"(<?xml version="1.0" encoding="UTF-8"?>)"
                 R"(<s:worksheet xmlns:s="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:ext="urn:foreign:ext"><s:sheetData>)"
                 R"(<ext:row r="99"><ext:c r="A99"><ext:v>777</ext:v></ext:c></ext:row>)"
                 R"(<s:row r="1"><ext:c r="A1"><ext:v>999</ext:v></ext:c><s:c ext:r="Z99"><s:v>10</s:v></s:c><s:c><s:v>20</s:v></s:c><s:c r="D1"><s:v>40</s:v></s:c></s:row>)"
                 R"(</s:sheetData></s:worksheet>)"},
            });
            std::vector<std::pair<uint32_t, std::vector<std::pair<uint32_t, std::string>>>> rows;
            REQUIRE(read_all_rows(p, rows) == OPENXML_OK);
            REQUIRE(rows.size() == 1 && rows[0].first == 0 && rows[0].second.size() == 3);
            REQUIRE(rows[0].second[0].first == 0 && rows[0].second[0].second == "10");
            REQUIRE(rows[0].second[1].first == 1 && rows[0].second[1].second == "20");
            REQUIRE(rows[0].second[2].first == 3 && rows[0].second[2].second == "40");
        }

        // (b) Strict OOXML namespace + non-default SST URI + ignored <rPh>.
        {
            const auto p = base_dir / "ns_strict_custom_sst.xlsx";
            write_stored_xlsx(p, {
                {"xl/workbook.xml",
                 R"(<?xml version="1.0" encoding="UTF-8"?><workbook xmlns="http://purl.oclc.org/ooxml/spreadsheetml/main" xmlns:r="http://purl.oclc.org/ooxml/officeDocument/relationships"><sheets><sheet name="Strict" sheetId="1" r:id="rId1"/></sheets></workbook>)"},
                {"xl/_rels/workbook.xml.rels",
                 R"(<?xml version="1.0" encoding="UTF-8"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://purl.oclc.org/ooxml/officeDocument/relationships/worksheet" Target="worksheets/sheet1.xml"/><Relationship Id="rId2" Type="http://purl.oclc.org/ooxml/officeDocument/relationships/sharedStrings" Target="customStrings.xml"/></Relationships>)"},
                {"xl/customStrings.xml",
                 R"(<?xml version="1.0" encoding="UTF-8"?><sst xmlns="http://purl.oclc.org/ooxml/spreadsheetml/main"><si><t>kanji</t><rPh sb="0" eb="1"><t>rub</t></rPh></si></sst>)"},
                {"xl/worksheets/sheet1.xml",
                 R"(<?xml version="1.0" encoding="UTF-8"?><worksheet xmlns="http://purl.oclc.org/ooxml/spreadsheetml/main"><sheetData><row r="1"><c r="A1" t="s"><v>0</v></c></row></sheetData></worksheet>)"},
            });
            std::vector<std::pair<uint32_t, std::vector<std::pair<uint32_t, std::string>>>> rows;
            REQUIRE(read_all_rows(p, rows) == OPENXML_OK);
            REQUIRE(rows.size() == 1 && rows[0].second.size() == 1 && rows[0].second[0].second == "kanji");
        }

        // (c) Invalid / mismatched cell A1 references rejected.
        for (const char* bad_r : {"A", "A2", "1A", "XFE1", "A0"}) {
            const auto p = base_dir / (std::string("bad_ref_") + bad_r + ".xlsx");
            write_stored_xlsx(p, {
                {"xl/workbook.xml", wb_trans},
                {"xl/_rels/workbook.xml.rels", rels_trans},
                {"xl/worksheets/sheet1.xml",
                 std::string(R"(<?xml version="1.0" encoding="UTF-8"?><worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData><row r="1"><c r=")") + bad_r + R"("><v>1</v></c></row></sheetData></worksheet>)"},
            });
            std::vector<std::pair<uint32_t, std::vector<std::pair<uint32_t, std::string>>>> rows;
            REQUIRE(read_all_rows(p, rows) != OPENXML_OK);
        }

        // (d) >70 KiB worksheet so rows/cells straddle the 64 KiB chunk boundary.
        {
            const auto p = base_dir / "chunk_boundary.xlsx";
            std::string ws = R"(<?xml version="1.0" encoding="UTF-8"?><worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)";
            constexpr int kBoundaryRows = 1200;
            for (int r = 1; r <= kBoundaryRows; ++r) {
                ws += "<row r=\"" + std::to_string(r) + "\"><c r=\"A" + std::to_string(r) +
                      "\" t=\"inlineStr\"><is><t>payload_" + std::to_string(r) + "_" +
                      std::string(32, 'x') + "</t></is></c></row>";
            }
            ws += "</sheetData></worksheet>";
            REQUIRE(ws.size() > 70u * 1024u);
            write_stored_xlsx(p, {
                {"xl/workbook.xml", wb_trans},
                {"xl/_rels/workbook.xml.rels", rels_trans},
                {"xl/worksheets/sheet1.xml", ws},
            });
            std::vector<std::pair<uint32_t, std::vector<std::pair<uint32_t, std::string>>>> rows;
            REQUIRE(read_all_rows(p, rows) == OPENXML_OK);
            REQUIRE(rows.size() == kBoundaryRows);
            REQUIRE(rows[0].second[0].second == "payload_1_" + std::string(32, 'x'));
            REQUIRE(rows[kBoundaryRows - 1].second[0].second == "payload_" + std::to_string(kBoundaryRows) + "_" + std::string(32, 'x'));
        }

        // Compressed (method = 8) XML streaming tests: real zlib DEFLATE via openxml_doc_save_zip
        // and multi-block RFC 1951 stored-block DEFLATE for adversarial/malformed cases.
        {
            auto read_zip_methods = [](const std::string& zip) {
                std::vector<std::pair<std::string, uint16_t>> out;
                if (zip.size() < 22u) return out;
                size_t eocd = zip.size() - 22u;
                auto u16 = [&](size_t off) -> uint16_t {
                    return static_cast<uint16_t>(static_cast<unsigned char>(zip[off]) |
                                                 (static_cast<unsigned char>(zip[off + 1]) << 8));
                };
                auto u32 = [&](size_t off) -> uint32_t {
                    return static_cast<uint32_t>(static_cast<unsigned char>(zip[off])) |
                           (static_cast<uint32_t>(static_cast<unsigned char>(zip[off + 1])) << 8) |
                           (static_cast<uint32_t>(static_cast<unsigned char>(zip[off + 2])) << 16) |
                           (static_cast<uint32_t>(static_cast<unsigned char>(zip[off + 3])) << 24);
                };
                while (eocd > 0 && u32(eocd) != 0x06054b50u) --eocd;
                if (u32(eocd) != 0x06054b50u) return out;
                const uint16_t count = u16(eocd + 10u);
                size_t pos = u32(eocd + 16u);
                for (uint16_t i = 0; i < count && pos + 46u <= zip.size(); ++i) {
                    if (u32(pos) != 0x02014b50u) break;
                    const uint16_t method = u16(pos + 10u);
                    const uint16_t nlen = u16(pos + 28u);
                    const uint16_t elen = u16(pos + 30u);
                    const uint16_t clen = u16(pos + 32u);
                    if (pos + 46u + nlen > zip.size()) break;
                    out.push_back({zip.substr(pos + 46u, nlen), method});
                    pos += 46u + nlen + elen + clen;
                }
                return out;
            };

            auto method_of = [&](const std::string& zip, const std::string& name) -> int {
                for (const auto& [entry_name, m] : read_zip_methods(zip)) {
                    if (entry_name == name) return static_cast<int>(m);
                }
                return -1;
            };

            auto compress_xlsx_via_save = [&](const std::vector<std::pair<std::string, std::string>>& items,
                                              const std::filesystem::path& out_path) -> int {
                std::vector<std::pair<std::string, std::string>> full = items;
                bool has_ct = false, has_rels = false;
                for (const auto& [n, d] : full) {
                    if (n == "[Content_Types].xml") has_ct = true;
                    if (n == "_rels/.rels") has_rels = true;
                }
                if (!has_ct) {
                    full.push_back({"[Content_Types].xml",
                        R"(<?xml version="1.0" encoding="UTF-8"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/></Types>)"});
                }
                if (!has_rels) {
                    full.push_back({"_rels/.rels",
                        R"(<?xml version="1.0" encoding="UTF-8"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/></Relationships>)"});
                }
                const auto stored = base_dir / "_tmp_stored_for_save.xlsx";
                write_stored_xlsx(stored, full);
                std::ifstream ifs(stored, std::ios::binary);
                std::string bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
                openxml_doc_t* doc{};
                REQUIRE(openxml_doc_open_zip(env, bytes.data(), bytes.size(), nullptr, &doc) == OPENXML_OK && doc);
                // Re-write target XML entries so openxml_doc_save_zip encodes them as real zlib DEFLATE (method 8).
                for (const auto& [n, d] : items) {
                    if (n == "xl/worksheets/sheet1.xml" || n == "xl/sharedStrings.xml" || n == "xl/customStrings.xml") {
                        openxml_cmd_package_write_part_xml_t req{};
                        req.hdr.struct_size = sizeof(req);
                        req.part_uri = sv(n);
                        req.xml = sv(d);
                        openxml_edit_receipt_t rc{};
                        REQUIRE(openxml_package_inspect_write_part_xml(doc, nullptr, &req, &rc, nullptr) == OPENXML_OK);
                    }
                }
                openxml_blob_lease_t* lease{};
                REQUIRE(openxml_doc_save_zip(doc, &lease, nullptr) == OPENXML_OK && lease);
                const void* ptr{};
                uint64_t len{};
                REQUIRE(openxml_blob_data(lease, &ptr, &len) == OPENXML_OK);
                const std::string saved(static_cast<const char*>(ptr), static_cast<size_t>(len));
                openxml_blob_release(lease);
                openxml_doc_release(doc);
                REQUIRE(method_of(saved, "xl/worksheets/sheet1.xml") == 8);
                for (const auto& [n, d] : items) {
                    if (n == "xl/sharedStrings.xml" || n == "xl/customStrings.xml") {
                        REQUIRE(method_of(saved, n) == 8);
                    }
                }
                std::ofstream ofs(out_path, std::ios::binary);
                ofs.write(saved.data(), static_cast<std::streamsize>(saved.size()));
                return 0;
            };

            auto rfc1951_stored_deflate = [](std::string_view input) {
                std::string out;
                constexpr size_t kBlock = 16384u;
                size_t pos = 0;
                do {
                    const size_t n = std::min<size_t>(kBlock, input.size() - pos);
                    const bool final_block = (pos + n == input.size());
                    const uint16_t len = static_cast<uint16_t>(n);
                    const uint16_t nlen = static_cast<uint16_t>(~len);
                    out.push_back(static_cast<char>(final_block ? 0x01 : 0x00));
                    out.push_back(static_cast<char>(len & 0xFFu));
                    out.push_back(static_cast<char>((len >> 8) & 0xFFu));
                    out.push_back(static_cast<char>(nlen & 0xFFu));
                    out.push_back(static_cast<char>((nlen >> 8) & 0xFFu));
                    if (n > 0) out.append(input.data() + pos, n);
                    pos += n;
                } while (pos < input.size());
                return out;
            };

            auto write_deflated_xlsx = [&](const std::filesystem::path& path,
                                           const std::vector<std::pair<std::string, std::string>>& items,
                                           std::string_view corrupt_crc_entry = {},
                                           std::string_view truncate_entry = {}) {
                auto crc32_fn = [](const std::string& s) -> uint32_t {
                    uint32_t crc = 0xFFFFFFFFu;
                    for (unsigned char b : s) {
                        crc ^= b;
                        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
                    }
                    return ~crc;
                };
                std::string z;
                std::vector<uint32_t> offsets, crcs, comp_sizes, uncomp_sizes;
                auto put16 = [&](uint16_t v) { z.push_back(char(v & 0xFFu)); z.push_back(char((v >> 8) & 0xFFu)); };
                auto put32 = [&](uint32_t v) { for (int s = 0; s < 32; s += 8) z.push_back(char((v >> s) & 0xFFu)); };
                for (const auto& [name, data] : items) {
                    std::string comp = rfc1951_stored_deflate(data);
                    if (!truncate_entry.empty() && name == truncate_entry && comp.size() > 8u) {
                        comp.resize(comp.size() - 8u);
                    }
                    uint32_t crc = crc32_fn(data);
                    if (!corrupt_crc_entry.empty() && name == corrupt_crc_entry) {
                        crc ^= 1u;
                    }
                    offsets.push_back(static_cast<uint32_t>(z.size()));
                    crcs.push_back(crc);
                    comp_sizes.push_back(static_cast<uint32_t>(comp.size()));
                    uncomp_sizes.push_back(static_cast<uint32_t>(data.size()));
                    put32(0x04034b50u); put16(20u); put16(0u); put16(8u); put16(0u); put16(0u);
                    put32(crc); put32(comp_sizes.back()); put32(uncomp_sizes.back());
                    put16(uint16_t(name.size())); put16(0u);
                    z.append(name); z.append(comp);
                }
                const uint32_t cd_off = static_cast<uint32_t>(z.size());
                for (size_t i = 0; i < items.size(); ++i) {
                    const auto& [name, data] = items[i];
                    put32(0x02014b50u); put16(20u); put16(20u); put16(0u); put16(8u); put16(0u); put16(0u);
                    put32(crcs[i]); put32(comp_sizes[i]); put32(uncomp_sizes[i]);
                    put16(uint16_t(name.size())); put16(0u); put16(0u); put16(0u); put16(0u); put32(0u);
                    put32(offsets[i]); z.append(name);
                }
                const uint32_t cd_sz = static_cast<uint32_t>(z.size()) - cd_off;
                put32(0x06054b50u); put16(0u); put16(0u);
                put16(uint16_t(items.size())); put16(uint16_t(items.size()));
                put32(cd_sz); put32(cd_off); put16(0u);
                std::ofstream ofs(path, std::ios::binary);
                ofs.write(z.data(), static_cast<std::streamsize>(z.size()));
            };

            const auto deflated_path = base_dir / "deflated_real.xlsx";

            // (e) Real zlib DEFLATE parity for mixed/prefixed namespaces, foreign elements, strict OOXML, and <rPh>.
            {
                const std::string ws = ws_head + R"(<row><c><v>10</v></c></row>)" +
                    "<s:row xmlns:s=\"" + ns + R"("><s:c t="s"><s:v>0</s:v></s:c>)"
                    R"(<c t="s"><v>1</v></c><c><v xmlns="urn:other">999</v></c>)"
                    R"(<c xmlns="urn:other"><v>666</v></c><c><v>40</v></c></s:row>)"
                    R"(<row><c><v>50</v></c></row>)" + ws_tail +
                    "<!--" + std::string(512, ' ') + "-->";
                const std::string sst = sst_head + "<s:si xmlns:s=\"" + ns +
                    R"("><s:t>one</s:t><rPh sb="0" eb="1"><t>rub</t></rPh></s:si>)"
                    R"(<si xmlns="urn:other"><t>skip</t></si>)"
                    R"(<si><t xmlns="urn:other">ignore</t><t>two</t></si></sst>)" +
                    "<!--" + std::string(512, ' ') + "-->";
                REQUIRE(!compress_xlsx_via_save(
                    {{"xl/workbook.xml", wb_trans}, {"xl/_rels/workbook.xml.rels", rels_trans},
                     {"xl/worksheets/sheet1.xml", ws}, {"xl/sharedStrings.xml", sst}},
                    deflated_path));
                Rows rows;
                REQUIRE(read_all_rows(deflated_path, rows) == OPENXML_OK);
                const Rows expected{{0, {{0, "10"}}}, {1, {{0, "one"}, {1, "two"}, {3, "40"}}}, {2, {{0, "50"}}}};
                REQUIRE(rows == expected);

                // Strict OOXML + custom SST URI + <rPh> via real DEFLATE.
                const std::string strict_pad = "<!--" + std::string(512, ' ') + "-->";
                REQUIRE(!compress_xlsx_via_save({
                    {"xl/workbook.xml",
                     R"(<?xml version="1.0" encoding="UTF-8"?><workbook xmlns="http://purl.oclc.org/ooxml/spreadsheetml/main" xmlns:r="http://purl.oclc.org/ooxml/officeDocument/relationships"><sheets><sheet name="Strict" sheetId="1" r:id="rId1"/></sheets></workbook>)"},
                    {"xl/_rels/workbook.xml.rels",
                     R"(<?xml version="1.0" encoding="UTF-8"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://purl.oclc.org/ooxml/officeDocument/relationships/worksheet" Target="worksheets/sheet1.xml"/><Relationship Id="rId2" Type="http://purl.oclc.org/ooxml/officeDocument/relationships/sharedStrings" Target="customStrings.xml"/></Relationships>)"},
                    {"xl/customStrings.xml",
                     std::string(R"(<?xml version="1.0" encoding="UTF-8"?><sst xmlns="http://purl.oclc.org/ooxml/spreadsheetml/main"><si><t>kanji</t><rPh sb="0" eb="1"><t>rub</t></rPh></si></sst>)") + strict_pad},
                    {"xl/worksheets/sheet1.xml",
                     std::string(R"(<?xml version="1.0" encoding="UTF-8"?><worksheet xmlns="http://purl.oclc.org/ooxml/spreadsheetml/main"><sheetData><row r="1"><c r="A1" t="s"><v>0</v></c></row></sheetData></worksheet>)") + strict_pad},
                }, deflated_path));
                REQUIRE(read_all_rows(deflated_path, rows) == OPENXML_OK);
                REQUIRE(rows == (Rows{{0, {{0, "kanji"}}}}));
            }

            // (f) Real zlib DEFLATE 64 KiB parse_entry boundary splits for entities and multi-byte UTF-8.
            {
                // Use pseudo-random comment padding so zlib compresses with method 8
                // while staying within the package max_ratio limit.
                auto comment_pad = [](size_t n) {
                    std::string s;
                    s.reserve(n);
                    uint32_t x = 0x12345678u;
                    for (size_t i = 0; i < n; ++i) {
                        x = x * 1664525u + 1013904223u;
                        s.push_back(static_cast<char>('a' + ((x >> 16) % 26u)));
                    }
                    return s;
                };
                const std::vector<std::pair<std::string, std::string>> cases = {
                    {"&amp;", "&"},
                    {"&#65;", "A"},
                    {"&#x4E2D;", "\xe4\xb8\xad"},
                    {"&#x1f600;", "\xf0\x9f\x98\x80"},
                    {"\xc3\xa9", "\xc3\xa9"},
                    {"\xe4\xb8\xad", "\xe4\xb8\xad"},
                    {"\xf0\x9f\x98\x80", "\xf0\x9f\x98\x80"},
                };
                Rows rows;
                for (const auto& [encoded, decoded] : cases) {
                    for (size_t split = 1; split < encoded.size(); ++split) {
                        auto align = [&](const std::string& head, const std::string& tag) {
                            const size_t pad_len = 65536u - head.size() - 7u - tag.size() - split;
                            return head + "<!--" + comment_pad(pad_len) + "-->" + tag + encoded;
                        };
                        const auto sst = align(sst_head, "<si><t>") + "</t></si></sst>";
                        for (bool formula : {false, true}) {
                            const auto ws = (formula ? align(ws_head, "<row><c><f>") + "</f>" :
                                align(ws_head, R"(<row><c t="inlineStr"><is><t>)") + "</t></is>") +
                                R"(</c><c t="s"><v>0</v></c></row>)" + ws_tail;
                            REQUIRE(!compress_xlsx_via_save(
                                {{"xl/workbook.xml", wb_trans}, {"xl/_rels/workbook.xml.rels", rels_trans},
                                 {"xl/worksheets/sheet1.xml", ws}, {"xl/sharedStrings.xml", sst}},
                                deflated_path));
                            const Rows expected{{0, {{0, (formula ? "=" : "") + decoded}, {1, decoded}}}};
                            REQUIRE(read_all_rows(deflated_path, rows) == OPENXML_OK && rows == expected);
                        }
                    }
                }
            }

            // (g) Multi-chunk real zlib DEFLATE worksheet (>128 KiB uncompressed) with windowing + SST lookups.
            {
                std::string ws = ws_head;
                constexpr int kRows = 2400;
                for (int r = 1; r <= kRows; ++r) {
                    ws += "<row r=\"" + std::to_string(r) + "\"><c r=\"A" + std::to_string(r) +
                          "\" t=\"inlineStr\"><is><t>row_" + std::to_string(r) + "_" +
                          std::string(36, 'z') + "</t></is></c><c r=\"B" + std::to_string(r) +
                          "\" t=\"s\"><v>" + std::to_string((r - 1) % 2) + "</v></c></row>";
                }
                ws += ws_tail;
                REQUIRE(ws.size() > 128u * 1024u);
                const std::string sst = sst_head + "<si><t>even_tag</t></si><si><t>odd_tag</t></si></sst>" +
                    "<!--" + std::string(512, ' ') + "-->";
                REQUIRE(!compress_xlsx_via_save(
                    {{"xl/workbook.xml", wb_trans}, {"xl/_rels/workbook.xml.rels", rels_trans},
                     {"xl/worksheets/sheet1.xml", ws}, {"xl/sharedStrings.xml", sst}},
                    deflated_path));
                openxml_sheet_stream_reader_options_t opts{};
                openxml_sheet_stream_reader_options_init(&opts);
                openxml_sheet_stream_reader_set_window(&opts, 1200u, 5u);
                Rows rows;
                REQUIRE(read_all_rows(deflated_path, rows, &opts) == OPENXML_OK);
                REQUIRE(rows.size() == 5u);
                for (size_t i = 0; i < 5u; ++i) {
                    const uint32_t r0 = 1200u + static_cast<uint32_t>(i);
                    const int r1 = static_cast<int>(r0 + 1u);
                    REQUIRE(rows[i].first == r0);
                    REQUIRE(rows[i].second.size() == 2u);
                    REQUIRE(rows[i].second[0].second == "row_" + std::to_string(r1) + "_" + std::string(36, 'z'));
                    REQUIRE(rows[i].second[1].second == (((r1 - 1) % 2) == 0 ? "even_tag" : "odd_tag"));
                }
            }

            // (h) Compressed (method = 8) error and security limit cases.
            {
                const auto adv_path = base_dir / "deflated_adv.xlsx";
                const std::string good_ws = ws_head + R"(<row r="1"><c r="A1" t="s"><v>0</v></c></row>)" + ws_tail;
                const std::string good_sst = sst_head + "<si><t>hello_compressed</t></si></sst>";
                const std::vector<std::pair<std::string, std::string>> base_items = {
                    {"xl/workbook.xml", wb_trans},
                    {"xl/_rels/workbook.xml.rels", rels_trans},
                    {"xl/worksheets/sheet1.xml", good_ws},
                    {"xl/sharedStrings.xml", good_sst},
                };
                Rows rows;

                // Corrupt CRC on compressed worksheet & compressed SST.
                write_deflated_xlsx(adv_path, base_items, "xl/worksheets/sheet1.xml");
                REQUIRE(read_all_rows(adv_path, rows) == OPENXML_ERR_MALFORMED_ARCHIVE);
                write_deflated_xlsx(adv_path, base_items, "xl/sharedStrings.xml");
                REQUIRE(read_all_rows(adv_path, rows) == OPENXML_ERR_MALFORMED_ARCHIVE);

                // Truncated deflate stream on compressed worksheet & compressed SST.
                write_deflated_xlsx(adv_path, base_items, {}, "xl/worksheets/sheet1.xml");
                REQUIRE(read_all_rows(adv_path, rows) == OPENXML_ERR_MALFORMED_ARCHIVE);
                write_deflated_xlsx(adv_path, base_items, {}, "xl/sharedStrings.xml");
                REQUIRE(read_all_rows(adv_path, rows) == OPENXML_ERR_MALFORMED_ARCHIVE);

                // max_part_bytes exceeded on compressed worksheet.
                write_deflated_xlsx(adv_path, base_items);
                openxml_sheet_stream_reader_options_t opts{};
                openxml_sheet_stream_reader_options_init(&opts);
                openxml_sheet_stream_reader_set_limits(&opts, 0, 16u, 0, 0);
                REQUIRE(read_all_rows(adv_path, rows, &opts) == OPENXML_ERR_SECURITY_LIMIT);

                // max_shared_string_bytes exceeded on compressed SST.
                openxml_sheet_stream_reader_options_init(&opts);
                openxml_sheet_stream_reader_set_limits(&opts, 0, 0, 0, 4u);
                REQUIRE(read_all_rows(adv_path, rows, &opts) == OPENXML_ERR_SECURITY_LIMIT);

                // max_row_bytes exceeded mid-stream on compressed worksheet.
                const std::string big_row_ws = ws_head +
                    R"(<row r="1"><c r="A1" t="inlineStr"><is><t>)" + std::string(4096, 'q') +
                    R"(</t></is></c></row>)" + ws_tail;
                write_deflated_xlsx(adv_path, {
                    {"xl/workbook.xml", wb_trans}, {"xl/_rels/workbook.xml.rels", rels_trans},
                    {"xl/worksheets/sheet1.xml", big_row_ws}, {"xl/sharedStrings.xml", good_sst},
                });
                openxml_sheet_stream_reader_options_init(&opts);
                openxml_sheet_stream_reader_set_limits(&opts, 0, 0, 256u, 0);
                REQUIRE(read_all_rows(adv_path, rows, &opts) == OPENXML_ERR_SECURITY_LIMIT);

                // <!DOCTYPE ...> inside compressed XML -> OPENXML_ERR_SECURITY_LIMIT.
                write_deflated_xlsx(adv_path, {
                    {"xl/workbook.xml", wb_trans}, {"xl/_rels/workbook.xml.rels", rels_trans},
                    {"xl/worksheets/sheet1.xml",
                     std::string(R"(<?xml version="1.0"?><!DOCTYPE worksheet []>)") + good_ws},
                    {"xl/sharedStrings.xml", good_sst},
                });
                REQUIRE(read_all_rows(adv_path, rows) == OPENXML_ERR_SECURITY_LIMIT);

                // Malformed XML / bad entity inside compressed XML -> OPENXML_ERR_INVALID_UTF8_OR_XML.
                write_deflated_xlsx(adv_path, {
                    {"xl/workbook.xml", wb_trans}, {"xl/_rels/workbook.xml.rels", rels_trans},
                    {"xl/worksheets/sheet1.xml",
                     ws_head + R"(<row r="1"><c r="A1" t="str"><v>&unknown;</v></c></row>)" + ws_tail},
                    {"xl/sharedStrings.xml", good_sst},
                });
                REQUIRE(read_all_rows(adv_path, rows) == OPENXML_ERR_INVALID_UTF8_OR_XML);
            }
        }
    }

    remove_quiet(base_dir);
    REQUIRE(openxml_env_destroy(env) == OPENXML_OK);
    return 0;
}
