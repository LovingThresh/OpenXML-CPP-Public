#include <openxml/c/openxml_abi.h>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Editing:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
namespace {
openxml_str_t text(std::string_view s) {
    openxml_str_t result{};
    result.ptr = s.data();
    result.byte_len = static_cast<uint32_t>(s.size());
    return result;
}
bool state(openxml_doc_t* doc, unsigned expected, uint64_t version) {
    uint32_t actual{};
    uint64_t revision{};
    return !openxml_doc_state(doc, &actual, &revision) && actual == expected && revision == version;
}
std::string snapshot(openxml_doc_t* doc) {
    uint64_t size{};
    if (openxml_doc_snapshot(doc, nullptr, 0, &size)) return "error";
    std::string data(size, '\0');
    return openxml_doc_snapshot(doc, data.data(), size, &size) ? "error" : data;
}
struct Sink {
    openxml_doc_t* doc;
    uint64_t limit;
    unsigned commits{}, aborts{}, writes{};
    bool reentered{};
    static uint64_t write(void* p, const void*, uint64_t size) {
        auto& s = *static_cast<Sink*>(p);
        ++s.writes;
        openxml_tx_t* nested{};
        s.reentered = state(s.doc, OPENXML_DOC_STATE_PUBLISHING, 0) &&
            openxml_tx_begin(s.doc, nullptr, &nested) == OPENXML_ERR_TX_CONFLICT &&
            openxml_doc_restrict_writes(s.doc) == OPENXML_ERR_TX_CONFLICT;
        return size < s.limit ? size : s.limit;
    }
    static uint32_t commit(void* p) {
        ++static_cast<Sink*>(p)->commits;
        return OPENXML_PUBLISH_OUTCOME_PUBLISHED;
    }
    static void abort(void* p) { ++static_cast<Sink*>(p)->aborts; }
};

constexpr std::string_view flat_sample = R"(<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">
<p:part p:name="/a.xml" p:contentType="application/xml"><p:xmlData><a>old</a></p:xmlData></p:part>
</p:package>)";

int receipt_capacity(openxml_env_t* env) {
    openxml_doc_t* doc{};
    CHECK(!openxml_doc_open_flat(env, flat_sample.data(), flat_sample.size(), 0, nullptr, &doc));
    Sink sink{doc, UINT64_MAX};
    openxml_publish_key_t key{};
    key.principal_id = text("writer");
    auto publish = [&](unsigned id, int expected, uint64_t revision, bool replayed) {
        openxml_tx_t* tx{};
        openxml_stage_t* handle{};
        openxml_publish_receipt_t receipt{};
        const auto client = std::to_string(id);
        key.client_idempotency_key = text(client);
        const auto content = "<a>" + client + "</a>";
        auto uri = text("a.xml"), xml = text(content);
        CHECK(!openxml_tx_begin(doc, nullptr, &tx));
        CHECK(!openxml_tx_write_xml(tx, &uri, &xml, nullptr));
        CHECK(!openxml_tx_stage(tx, OPENXML_STAGE_FORMAT_FLAT, &key, 0, nullptr, &handle));
        openxml_tx_release(tx);
        CHECK(openxml_stage_finalize_stream(handle, &sink, Sink::write, nullptr, nullptr, &receipt) == expected);
        CHECK(receipt.revision == revision && receipt.replayed == (replayed ? 1u : 0u));
        CHECK(expected ? (!receipt.written && !receipt.outcome) : receipt.outcome == OPENXML_PUBLISH_OUTCOME_PUBLISHED);
        openxml_stage_release(handle);
        return 0;
    };
    for (unsigned i = 0; i < 1024; ++i) CHECK(!publish(i, OPENXML_OK, i + 1, false));
    CHECK(!publish(1024, OPENXML_ERR_BUDGET_EXCEEDED, 1024, false));
    CHECK(!publish(0, OPENXML_OK, 1, true));
    CHECK(!publish(1023, OPENXML_OK, 1024, true));
    CHECK(sink.writes == 1024 && state(doc, OPENXML_DOC_STATE_READY, 1024));
    openxml_doc_release(doc);
    return 0;
}

int stream_publication(openxml_env_t* env) {
    openxml_doc_t* doc{};
    CHECK(!openxml_doc_open_flat(env, flat_sample.data(), flat_sample.size(), 0, nullptr, &doc));
    auto uri = text("a.xml"), xml = text("<a>new</a>");
    openxml_publish_key_t key{};
    key.principal_id = text("writer");
    key.client_idempotency_key = text("save");
    auto stage = [&](openxml_stage_t** result) {
        openxml_tx_t* tx{};
        if (openxml_tx_begin(doc, nullptr, &tx)) return false;
        bool ok = !openxml_tx_write_xml(tx, &uri, &xml, nullptr) &&
                  !openxml_tx_stage(tx, OPENXML_STAGE_FORMAT_FLAT, &key, 0, nullptr, result);
        openxml_tx_release(tx);
        return ok;
    };
    openxml_stage_t* handle{};
    CHECK(stage(&handle) && state(doc, OPENXML_DOC_STATE_PENDING, 0));
    openxml_stage_release(handle);
    CHECK(state(doc, OPENXML_DOC_STATE_READY, 0));
    Sink sink{doc, 5};
    openxml_publish_receipt_t receipt{};
    CHECK(stage(&handle));
    CHECK(openxml_stage_finalize_stream(handle, &sink, Sink::write, Sink::commit, nullptr, &receipt)
          == OPENXML_ERR_INVALID_ARGUMENT && !sink.writes);
    CHECK(openxml_stage_finalize_stream(handle, &sink, Sink::write, Sink::commit, Sink::abort, &receipt)
          == OPENXML_ERR_PUBLISH_IO);
    CHECK(sink.reentered && sink.aborts == 1 && !sink.commits && receipt.written == 5);
    CHECK(receipt.outcome == OPENXML_PUBLISH_OUTCOME_NOT_PUBLISHED && state(doc, OPENXML_DOC_STATE_READY, 0));
    openxml_stage_release(handle);
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        CHECK(stage(&handle));
        CHECK(openxml_stage_finalize_stream(handle, &sink, Sink::write, nullptr, nullptr, &receipt)
              == OPENXML_ERR_PUBLISH_UNCERTAIN);
        CHECK(receipt.outcome == OPENXML_PUBLISH_OUTCOME_UNCERTAIN && receipt.written == 5);
        CHECK(receipt.replayed == attempt && sink.writes == 2 && state(doc, OPENXML_DOC_STATE_READY, 0));
        openxml_stage_release(handle);
    }
    ++key.session_epoch;
    sink.limit = UINT64_MAX;
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        CHECK(stage(&handle));
        CHECK(!openxml_stage_finalize_stream(handle, &sink, Sink::write, Sink::commit, Sink::abort, &receipt));
        CHECK(receipt.outcome == OPENXML_PUBLISH_OUTCOME_PUBLISHED && receipt.replayed == attempt);
        CHECK(sink.commits == 1 && sink.writes == 3 && receipt.revision == 1 && state(doc, OPENXML_DOC_STATE_READY, 1));
        openxml_stage_release(handle);
    }
    openxml_doc_release(doc);
    return 0;
}
}
int test_editing() {
    openxml_env_t* env{};
    openxml_doc_t* doc{};
    openxml_tx_t* tx{};
    CHECK(!openxml_env_create(nullptr, &env));
    CHECK(!stream_publication(env));
    CHECK(!receipt_capacity(env));
    CHECK(!openxml_env_record(env, 1) && !openxml_doc_create(env, &doc));
    openxml_borrow_t base{};
    CHECK(!openxml_doc_borrow(doc, &base));
    CHECK(!openxml_tx_begin(doc, &base, &tx));
    CHECK(state(doc, OPENXML_DOC_STATE_EDITING, 0));
    openxml_tx_t* other{};
    CHECK(openxml_tx_begin(doc, nullptr, &other) == OPENXML_ERR_TX_CONFLICT && !other);
    uint64_t candidate{};
#if OPENXML_ENABLE_WORD
    openxml_cmd_word_insert_columns_t cmd{};
    cmd.hdr.struct_size = sizeof(cmd);
    cmd.table_locator = text("table:0");
    cmd.col_count = 2;
    openxml_edit_receipt_t receipt{};
    auto insert = [&] { return openxml_cmd_exec(doc, tx, OPENXML_OP_WORD_TABLE_INSERT_COLUMNS,
                                               &cmd, &receipt, nullptr); };
    CHECK(!insert() && snapshot(doc).empty());
    cmd.insert_at_col0 = 62;
    CHECK(insert() && state(doc, OPENXML_DOC_STATE_READY, 0) && snapshot(doc).empty());
    CHECK(openxml_tx_prepare(tx, &candidate, nullptr) == OPENXML_ERR_STALE_LOCATOR);
    openxml_tx_release(tx);
    CHECK(!openxml_tx_begin(doc, &base, &tx));
    cmd.insert_at_col0 = 0;
    CHECK(!insert());
    uint64_t mark{};
    CHECK(!openxml_tx_savepoint(tx, &mark) && !insert());
    CHECK(!openxml_tx_rollback_to(tx, mark) && openxml_tx_rollback_to(tx, mark) == OPENXML_ERR_STALE_LOCATOR);
    CHECK(!insert() && snapshot(doc).empty());
    CHECK(!openxml_tx_prepare(tx, &candidate, nullptr));
    CHECK(state(doc, OPENXML_DOC_STATE_PENDING, 0) && snapshot(doc).empty());
    CHECK(openxml_tx_publish(tx, candidate+1) == OPENXML_ERR_TX_CONFLICT);
    CHECK(!openxml_tx_publish(tx, candidate) && state(doc, OPENXML_DOC_STATE_READY, 1));
    CHECK(openxml_doc_check(doc, &base) == OPENXML_ERR_STALE_LOCATOR);
    openxml_tx_release(tx);
    CHECK(openxml_tx_begin(doc, &base, &tx) == OPENXML_ERR_STALE_LOCATOR && !tx);
    openxml_doc_t* replay{};
    CHECK(!openxml_doc_replay(doc, &replay) && snapshot(replay) == snapshot(doc));
    CHECK(state(replay, OPENXML_DOC_STATE_READY, 1));
    openxml_doc_release(replay);
    CHECK(!openxml_tx_begin(doc, nullptr, &tx));
#endif
    CHECK(!openxml_tx_rollback(tx));
    openxml_tx_release(tx);
    CHECK(!openxml_tx_begin(doc, nullptr, &tx));
    CHECK(!openxml_tx_prepare(tx, &candidate, nullptr));
    CHECK(!openxml_doc_restrict_writes(doc));
    CHECK(openxml_tx_publish(tx, candidate) == OPENXML_ERR_READ_ONLY);
    openxml_tx_release(tx);
    CHECK(openxml_tx_begin(doc, nullptr, &tx) == OPENXML_ERR_READ_ONLY && !tx);
    openxml_doc_release(doc);
    CHECK(!openxml_doc_create(env, &doc) && !openxml_tx_begin(doc, nullptr, &tx));
    openxml_doc_release(doc);
    CHECK(openxml_tx_prepare(tx, &candidate, nullptr) == OPENXML_ERR_DOC_DETACHED);
    openxml_tx_release(tx);
    CHECK(!openxml_env_destroy(env));
    openxml_env_options_t options{};
    options.hdr.struct_size = sizeof(options);
    options.present_bits[0] = UINT64_C(1) << OPENXML_BUDGET_UNDO;
    options.undo = 1;
    CHECK(!openxml_env_create(&options, &env) && !openxml_doc_create(env, &doc));
    CHECK(!openxml_tx_begin(doc, nullptr, &tx));
    uint64_t unavailable = 42;
    CHECK(openxml_tx_savepoint(tx, &unavailable) == OPENXML_ERR_BUDGET_EXCEEDED && !unavailable);
    CHECK(state(doc, OPENXML_DOC_STATE_READY, 0) && snapshot(doc).empty());
    openxml_tx_release(tx);
    CHECK(!openxml_tx_begin(doc, nullptr, &tx) && !openxml_tx_rollback(tx));
    openxml_tx_release(tx);
    openxml_doc_release(doc);
    CHECK(!openxml_env_destroy(env));
#if OPENXML_ENABLE_WORD
    options.present_bits[0] = UINT64_C(1) << OPENXML_BUDGET_BLOB_LEASES;
    options.blob_leases = 1;
    CHECK(!openxml_env_create(&options, &env) && !openxml_doc_create(env, &doc));
    CHECK(!openxml_tx_begin(doc, nullptr, &tx) && !insert());
    openxml_stage_t* pending{};
    CHECK(!openxml_tx_stage(tx, OPENXML_STAGE_FORMAT_SNAPSHOT, nullptr, 0, nullptr, &pending));
    openxml_blob_lease_t* output{};
    openxml_publish_receipt_t result{};
    CHECK(openxml_stage_finalize_memory(pending, &output, &result) == OPENXML_ERR_BUDGET_EXCEEDED);
    CHECK(!output && !result.outcome && snapshot(doc).empty());
    openxml_stage_release(pending);
    CHECK(state(doc, OPENXML_DOC_STATE_READY, 0));
    openxml_tx_release(tx);
    openxml_doc_release(doc);
    CHECK(!openxml_env_destroy(env));
#endif
#if OPENXML_ENABLE_SHEET
    // Matrix preflight deduplicates repeated valid UTF-8 strings while rejecting
    // invalid sequences after cache promotion and under staging pressure.
    auto check_matrix_preflight = [](uint64_t staging_limit, bool expect_exec_budget) -> int {
        openxml_env_options_t env_opts{};
        env_opts.hdr.struct_size = sizeof(env_opts);
        env_opts.present_bits[0] = UINT64_C(1) << OPENXML_BUDGET_STAGING;
        env_opts.staging = staging_limit;
        openxml_env_t* senv{};
        openxml_doc_t* sdoc{};
        CHECK(!openxml_env_create(&env_opts, &senv) && !openxml_doc_create(senv, &sdoc));
        std::vector<std::string> pool;
        pool.reserve(160);
        for (unsigned i = 0; i < 160; ++i) {
            pool.push_back("中文明细-" + std::to_string(i) + " & <item>");
        }
        std::string distinct_copy = pool[0];
        std::vector<openxml_cell_value_t> cells;
        cells.reserve(322);
        for (unsigned i = 0; i < 160; ++i) {
            openxml_cell_value_t c{};
            c.kind = OPENXML_CELL_VALUE_KIND_TEXT;
            c.text_or_formula = text(pool[i]);
            cells.push_back(c);
        }
        for (unsigned i = 0; i < 160; ++i) {
            openxml_cell_value_t c{};
            c.kind = OPENXML_CELL_VALUE_KIND_TEXT;
            c.text_or_formula = text(i == 0 ? distinct_copy : pool[i]);
            cells.push_back(c);
        }
        openxml_sheet_matrix_write_req_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = text("sheet:0");
        req.cells.ptr = cells.data();
        req.cells.len = static_cast<uint32_t>(cells.size());
        req.cells.elem_stride = sizeof(openxml_cell_value_t);
        req.row_count = req.cells.len;
        req.col_count = 1;
        req.exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC;
        openxml_matrix_write_receipt_t mr{};
        openxml_error_t* err{};
        const auto valid_rc = openxml_cmd_exec(sdoc, nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, &req, &mr, &err);
        if (expect_exec_budget) {
            CHECK(valid_rc == OPENXML_ERR_BUDGET_EXCEEDED && err);
            openxml_error_detail_t detail{};
            CHECK(!openxml_error_detail(err, &detail));
            CHECK(detail.code == OPENXML_ERR_BUDGET_EXCEEDED &&
                  detail.phase == OPENXML_ERROR_PHASE_EXECUTION);
            openxml_error_release(err);
        } else {
            CHECK(!valid_rc && !err);
            CHECK(mr.processed == req.cells.len && state(sdoc, OPENXML_DOC_STATE_READY, 1));
        }
        const uint64_t expected_rev = expect_exec_budget ? 0 : 1;
        const auto good_snap = snapshot(sdoc);
        const char* bad_cases[] = {"\xED\xA0\x80", "\xEF\xBF\xBE", "ok\x01"};
        for (const char* bad : bad_cases) {
            openxml_cell_value_t bad_cell{};
            bad_cell.kind = OPENXML_CELL_VALUE_KIND_TEXT;
            bad_cell.text_or_formula = text(bad);
            cells.push_back(bad_cell);
            req.cells.ptr = cells.data();
            req.cells.len = static_cast<uint32_t>(cells.size());
            req.row_count = req.cells.len;
            err = nullptr;
            const auto rc = openxml_cmd_exec(sdoc, nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, &req, &mr, &err);
            CHECK(rc == OPENXML_ERR_INVALID_UTF8_OR_XML && err);
            openxml_error_detail_t detail{};
            CHECK(!openxml_error_detail(err, &detail));
            CHECK(detail.code == OPENXML_ERR_INVALID_UTF8_OR_XML &&
                  detail.phase == OPENXML_ERROR_PHASE_PREFLIGHT);
            openxml_error_release(err);
            CHECK(state(sdoc, OPENXML_DOC_STATE_READY, expected_rev) && snapshot(sdoc) == good_snap);
            cells.pop_back();
        }
        openxml_doc_release(sdoc);
        CHECK(!openxml_env_destroy(senv));
        return 0;
    };
    CHECK(!check_matrix_preflight(16u << 20, false));
    CHECK(!check_matrix_preflight(0, true));
#endif
    return 0;
}
