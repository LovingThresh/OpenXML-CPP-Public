#include <openxml/c/openxml_abi.h>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Runtime:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace {
std::string read(openxml_doc_t* doc) {
    uint64_t n{};
    if (openxml_doc_snapshot(doc, nullptr, 0, &n)) return "failed";
    std::string result(n, ' ');
    return openxml_doc_snapshot(doc, result.data(), n, &n) ? "failed" : result;
}
#if OPENXML_ENABLE_WORD && !defined(__wasm__)
int result_leases() {
    openxml_cmd_word_inspect_style_t query{};
    query.hdr.struct_size = sizeof(query);
    query.target_locator.ptr = "run:0";
    query.target_locator.byte_len = 5;
    openxml_env_t* env{};
    openxml_doc_t* doc{};
    openxml_view_t* view{};
    openxml_result_t* sample{};
    uint64_t cost{}, used{}, limit{};
    constexpr unsigned leases = 6;
    // Inspecting built-in defaults must fit without a 64 KiB staging slab.
    openxml_env_options_t small{};
    small.hdr.struct_size = sizeof(small);
    small.present_bits[0] = UINT64_C(1) << OPENXML_BUDGET_STAGING;
    small.staging = 4096;
    CHECK(!openxml_env_create(&small, &env) && !openxml_doc_create(env, &doc));
    CHECK(!openxml_view_acquire(doc, &view));
    CHECK(!openxml_view_inspect_word_style(view, &query, &sample, nullptr));
    CHECK(!openxml_env_budget(env, leases, &cost, &limit) && cost);
    openxml_result_release(sample);
    openxml_view_release(view);
    openxml_doc_release(doc);
    CHECK(!openxml_env_destroy(env));

    // No individual lane has enough credit. Exactly five held results fit,
    // including after a refund on a different thread from the creator.
    constexpr unsigned capacity = 5;
    openxml_env_options_t options{};
    options.hdr.struct_size = sizeof(options);
    options.present_bits[0] = UINT64_C(1) << leases;
    options.blob_leases = cost * (capacity + 1) - 1;
    CHECK(!openxml_env_create(&options, &env) && !openxml_doc_create(env, &doc));
    CHECK(!openxml_view_acquire(doc, &view));
    openxml_doc_release(doc);
    CHECK(!openxml_result_as_word_style(reinterpret_cast<openxml_result_t*>(view)));
    std::array<std::thread, 20> workers;
    std::array<openxml_result_t*, 20> results{};
    std::atomic_uint ready{}, failures{};
    for (unsigned i = 0; i < workers.size(); ++i) workers[i] = std::thread([&, i] {
        ++ready;
        while (ready.load() < workers.size()) std::this_thread::yield();
        auto rc = openxml_view_inspect_word_style(view, &query, &results[i], nullptr);
        if (rc != (results[i] ? OPENXML_OK : OPENXML_ERR_BUDGET_EXCEEDED)) ++failures;
    });
    for (auto& worker : workers) worker.join();
    CHECK(!failures && !openxml_env_budget(env, leases, &used, &limit));
    CHECK(limit == options.blob_leases && used == capacity * cost);
    openxml_result_t* last{};
    unsigned count{};
    for (auto* result : results) {
        if (!result) continue;
        auto* value = openxml_result_as_word_style(result);
        CHECK(value && value->font_size_pt100 == 1100);
        if (++count == capacity) {
            last = result;
            continue;
        }
        openxml_result_release(result);
        openxml_result_release(result);
        CHECK(!openxml_result_as_word_style(result));
    }
    CHECK(count == capacity && last && !openxml_env_budget(env, leases, &used, &limit) && used == cost);
    CHECK(!openxml_view_inspect_word_style(view, &query, &sample, nullptr));
    openxml_view_release(view);
    // The borrowed pointer must not be dereferenced across a racing release.
    // Two revokers must still reclaim the node and its debit exactly once.
    ready = 0;
    std::thread observer([&] {
        ++ready;
        while (ready.load() < 2) std::this_thread::yield();
        for (unsigned i = 0; i < 64; ++i) (void)openxml_result_as_word_style(sample);
        openxml_result_release(sample);
    });
    ++ready;
    while (ready.load() < 2) std::this_thread::yield();
    openxml_result_release(sample);
    observer.join();
    CHECK(!openxml_result_as_word_style(sample));
    CHECK(!openxml_env_budget(env, leases, &used, &limit) && used == cost);
    CHECK(openxml_env_destroy(env) == OPENXML_ERR_ENV_BUSY);
    CHECK(openxml_result_as_word_style(last) && !openxml_can_unload());
    openxml_result_release(last);
    CHECK(!openxml_env_budget(env, leases, &used, &limit) && !used);
    CHECK(!openxml_env_destroy(env) && openxml_can_unload());

    options.present_bits[0] = UINT64_C(1) << 5;
    options.blob_leases = 0;
    options.pinned_views = 1;
    CHECK(!openxml_env_create(&options, &env) && !openxml_doc_create(env, &doc));
    CHECK(openxml_view_acquire(doc, &view) == OPENXML_ERR_VIEW_PIN_BUDGET && !view);
    CHECK(!openxml_env_budget(env, 5, &used, &limit) && !used && limit == 1);
    openxml_doc_release(doc);
    CHECK(!openxml_env_destroy(env) && openxml_can_unload());
    return 0;
}
#endif

int runtime() {
#if OPENXML_ENABLE_WORD && !defined(__wasm__)
    CHECK(!result_leases());
#endif
    CHECK(openxml_can_unload());
    openxml_env_t* env{};
    CHECK(!openxml_env_create(nullptr, &env) && !openxml_can_unload());
    CHECK(!openxml_env_record(env, 1));
    for (unsigned b = 0; b != 7; ++b) {
        uint64_t used{}, limit{};
        CHECK(!openxml_env_budget(env, b, &used, &limit) && !used && limit > 0);
    }
    openxml_doc_t* doc{};
    CHECK(!openxml_doc_create(env, &doc));
    openxml_borrow_t borrowed{};
    CHECK(!openxml_doc_borrow(doc, &borrowed) && !openxml_doc_check(doc, &borrowed));
    openxml_cancel_t* cancel{};
    CHECK(!openxml_cancel_create(env, &cancel));
    openxml_error_t* error{};
    openxml_edit_receipt_t edit{};
    openxml_cmd_word_insert_columns_t cmd{};
    cmd.hdr.struct_size = sizeof(cmd);
    cmd.table_locator.ptr = "table:0";
    cmd.table_locator.byte_len = 7;
    cmd.col_count = 1;
    constexpr unsigned op = OPENXML_OP_WORD_TABLE_INSERT_COLUMNS;
    CHECK(openxml_cmd_exec(doc, nullptr, 0, &cmd, &edit, &error) == OPENXML_ERR_UNSUPPORTED_REQUIRED);
    CHECK(error);
    openxml_error_detail_t detail{};
    CHECK(!openxml_error_detail(error, &detail) && detail.category == OPENXML_ERROR_CATEGORY_CAPABILITY);
    CHECK(!detail.retryable && detail.path.byte_len);
#if !defined(__wasm__)
    std::atomic_uint failures{};
    std::array<std::thread, 8> workers;
    for (auto& worker : workers) worker = std::thread([&] {
        for (int i = 0; i < 128; ++i) {
            openxml_error_detail_t copy{};
            openxml_error_t* local{};
            openxml_edit_receipt_t unused{};
            if (openxml_cancel_request(cancel) || openxml_env_destroy(env) != OPENXML_ERR_ENV_BUSY ||
                openxml_error_detail(error, &copy) || copy.code != OPENXML_ERR_UNSUPPORTED_REQUIRED ||
                openxml_cmd_exec_cancelable(doc, nullptr, op, &cmd, &unused, &local, cancel) != OPENXML_ERR_CANCELLED ||
                openxml_error_detail(local, &copy) || copy.code != OPENXML_ERR_CANCELLED || !copy.retryable)
                ++failures;
            openxml_error_release(local);
        }
    });
    for (auto& worker : workers) worker.join();
    CHECK(!failures);
    // Race revocation against admission and churn enough tokens to reuse
    // buckets. Old tokens must stay stale even if node memory is recycled.
    openxml_cancel_t* shared{};
    CHECK(!openxml_cancel_create(env, &shared));
    std::atomic_uint ready{};
    for (auto& worker : workers) worker = std::thread([&] {
        ++ready;
        while (ready.load() < workers.size()) std::this_thread::yield();
        for (int i = 0; i < 512; ++i) {
            auto rc = openxml_cancel_poll(shared);
            if (rc != OPENXML_OK && rc != OPENXML_ERR_STALE_LOCATOR) ++failures;
            openxml_cancel_t* local{};
            if (openxml_cancel_create(env, &local) || local == shared || openxml_cancel_poll(local)) ++failures;
            openxml_cancel_release(local);
            if (openxml_cancel_poll(local) != OPENXML_ERR_STALE_LOCATOR) ++failures;
        }
    });
    while (ready.load() < workers.size()) std::this_thread::yield();
    openxml_cancel_release(shared);
    for (auto& worker : workers) worker.join();
    CHECK(!failures && openxml_cancel_poll(shared) == OPENXML_ERR_STALE_LOCATOR);
#if OPENXML_ENABLE_WORD
    openxml_view_t* view{};
    CHECK(!openxml_view_acquire(doc, &view));
    openxml_cmd_word_inspect_style_t query{};
    query.hdr.struct_size = sizeof(query);
    query.target_locator.ptr = "run:0";
    query.target_locator.byte_len = 5;
    ready = 0;
    for (auto& worker : workers) worker = std::thread([&] {
        openxml_result_t* retained{};
        if (openxml_view_inspect_word_style(view, &query, &retained, nullptr)) ++failures;
        ++ready;
        while (ready.load() < workers.size()) std::this_thread::yield();
        for (int i = 0; i < 128; ++i) {
            openxml_result_t* local{};
            auto rc = openxml_view_inspect_word_style(view, &query, &local, nullptr);
            if (rc == OPENXML_ERR_STALE_LOCATOR && !local) break;
            if (rc || !openxml_result_as_word_style(local)) ++failures;
            openxml_result_release(local);
        }
        auto value = openxml_result_as_word_style(retained);
        if (!value || value->font_size_pt100 != 1100) ++failures;
        openxml_result_release(retained);
        if (openxml_result_as_word_style(retained)) ++failures;
    });
    while (ready.load() < workers.size()) std::this_thread::yield();
    openxml_view_release(view);
    for (auto& worker : workers) worker.join();
    openxml_result_t* stale{};
    CHECK(!failures && openxml_view_inspect_word_style(view, &query, &stale, nullptr) == OPENXML_ERR_STALE_LOCATOR);
    CHECK(!stale);
#endif
#else
    CHECK(!openxml_cancel_request(cancel));
#endif
    CHECK(openxml_cancel_poll(cancel) == OPENXML_ERR_CANCELLED && read(doc).empty());
    openxml_cancel_release(cancel);
    CHECK(openxml_cancel_poll(cancel) == OPENXML_ERR_STALE_LOCATOR);
#if OPENXML_ENABLE_WORD
    std::string text = "original";
    openxml_str_t span{};
    span.ptr = text.data();
    span.byte_len = static_cast<uint32_t>(text.size());
    cmd.initial_cell_texts.ptr = &span;
    cmd.initial_cell_texts.elem_stride = sizeof(span);
    cmd.initial_cell_texts.len = 1;
    cmd.present_bits[0] = 2;
    CHECK(!openxml_cmd_exec(doc, nullptr, op, &cmd, &edit, nullptr));
    text[0] = 'X';
    CHECK(!openxml_cmd_exec(doc, nullptr, op, &cmd, &edit, nullptr));
    CHECK(openxml_doc_check(doc, &borrowed) == OPENXML_ERR_STALE_LOCATOR);
    openxml_doc_t* replay{};
    CHECK(!openxml_doc_replay(doc, &replay));
    CHECK(read(replay) == read(doc) && read(replay).find("original") != std::string::npos);
    CHECK(!openxml_doc_borrow(doc, &borrowed));
    CHECK(openxml_doc_check(replay, &borrowed) == OPENXML_ERR_STALE_LOCATOR);
    openxml_doc_release(replay);
#endif
    openxml_doc_release(doc);
    openxml_doc_t* replacement{};
    CHECK(!openxml_doc_create(env, &replacement) && replacement != doc);
    CHECK(openxml_doc_check(doc, &borrowed) == OPENXML_ERR_STALE_LOCATOR);
    openxml_doc_release(doc);
    openxml_doc_release(replacement);
    CHECK(openxml_env_destroy(env) == OPENXML_ERR_ENV_BUSY && !openxml_error_detail(error, &detail));
    openxml_error_release(error);
    for (unsigned b = 0; b != 7; ++b) {
        uint64_t used{}, limit{};
        CHECK(!openxml_env_budget(env, b, &used, &limit) && !used);
    }
    CHECK(!openxml_env_destroy(env) && openxml_can_unload());
    return 0;
}

int32_t dummy_password_provider(void*, char*, uint32_t, uint32_t*) { return OPENXML_ERR_FEATURE_DISABLED; }
void dummy_flight_hook(void*, uint32_t, uint64_t, const void*, uint64_t) {}

int reserved_abi_slots() {
    CHECK(openxml_can_unload());

    // 1. Older consumer smaller EnvOptions (80 bytes, original 7 budget fields).
    struct OldEnvOptions {
        openxml_hdr_t hdr;
        uint64_t present_bits[2];
        uint64_t budgets[7];
    };
    static_assert(sizeof(OldEnvOptions) == 80);
    OldEnvOptions old_env{};
    old_env.hdr.struct_size = sizeof(OldEnvOptions);
    old_env.present_bits[0] = UINT64_C(1) << 6;
    old_env.budgets[6] = 16u << 20;
    openxml_env_t* env{};
    CHECK(!openxml_env_create(reinterpret_cast<const openxml_env_options_t*>(&old_env), &env));
    uint64_t used{}, limit{};
    CHECK(!openxml_env_budget(env, 6, &used, &limit) && limit == (16u << 20));
    CHECK(!openxml_env_destroy(env) && openxml_can_unload());

    // Older consumer setting bit 7 beyond its 80-byte size must fail with ABI mismatch.
    old_env.present_bits[0] = UINT64_C(1) << 7;
    CHECK(openxml_env_create(reinterpret_cast<const openxml_env_options_t*>(&old_env), &env) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    CHECK(!env && openxml_can_unload());

    // Full EnvOptions: reserved flight_recorder_hook returns capability error.
    openxml_env_options_t full_env{};
    full_env.hdr.struct_size = sizeof(full_env);
    full_env.present_bits[0] = UINT64_C(1) << 7;
    full_env.flight_recorder_hook = &dummy_flight_hook;
    CHECK(openxml_env_create(&full_env, &env) == OPENXML_ERR_FEATURE_DISABLED && !env);

    // Unknown present_bits (word 0 and word 1), abi_minor, and non-zero hdr.flags are rejected cleanly.
    full_env.present_bits[0] = UINT64_C(1) << 9;
    CHECK(openxml_env_create(&full_env, &env) == OPENXML_ERR_UNSUPPORTED_REQUIRED && !env);
    full_env.present_bits[0] = 0;
    full_env.present_bits[1] = UINT64_C(1) << 0;
    CHECK(openxml_env_create(&full_env, &env) == OPENXML_ERR_UNSUPPORTED_REQUIRED && !env);
    full_env.present_bits[1] = 0;
    full_env.hdr.abi_minor = OPENXML_ABI_MINOR + 1;
    CHECK(openxml_env_create(&full_env, &env) == OPENXML_ERR_ABI_STRUCT_MISMATCH && !env);
    full_env.hdr.abi_minor = 0;
    full_env.hdr.flags = 1;
    CHECK(openxml_env_create(&full_env, &env) == OPENXML_ERR_ABI_STRUCT_MISMATCH && !env);
    full_env.hdr.flags = 0;
    full_env.hdr.struct_size = 8;
    CHECK(openxml_env_create(&full_env, &env) == OPENXML_ERR_ABI_STRUCT_MISMATCH && !env);

    // Create a clean environment for the remaining slot checks.
    CHECK(!openxml_env_create(nullptr, &env));

    // 2. OpenOptions: older 32-byte prefix, reserved password_provider, bad flags/reserved.
    static constexpr const char kUnsignedFlat[] =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<pkg:package xmlns:pkg=\"http://schemas.microsoft.com/office/2006/xmlPackage\">"
        "<pkg:part pkg:name=\"/word/document.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\">"
        "<pkg:xmlData><w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body><w:p/></w:body></w:document></pkg:xmlData>"
        "</pkg:part></pkg:package>";
    static constexpr const char kSignedFlat[] =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<pkg:package xmlns:pkg=\"http://schemas.microsoft.com/office/2006/xmlPackage\">"
        "<pkg:part pkg:name=\"/word/document.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\">"
        "<pkg:xmlData><w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body><w:p/></w:body></w:document></pkg:xmlData>"
        "</pkg:part>"
        "<pkg:part pkg:name=\"/_xmlsignatures/sig1.xml\" pkg:contentType=\"application/vnd.openxmlformats-package.digital-signature-xmlsignature+xml\">"
        "<pkg:xmlData><Signature xmlns=\"http://www.w3.org/2000/09/xmldsig#\"/></pkg:xmlData>"
        "</pkg:part></pkg:package>";

    struct OldOpenOptions {
        openxml_hdr_t hdr;
        uint64_t present_bits[2];
        uint32_t session;
        uint32_t reserved;
    };
    static_assert(sizeof(OldOpenOptions) == 32);
    OldOpenOptions old_open{};
    old_open.hdr.struct_size = sizeof(OldOpenOptions);
    old_open.present_bits[0] = UINT64_C(1) << 0;
    old_open.session = OPENXML_SESSION_PACKAGE;
    openxml_doc_t* doc{};
    CHECK(!openxml_doc_open_flat_ex(env, kUnsignedFlat, sizeof(kUnsignedFlat) - 1,
                                    reinterpret_cast<const openxml_open_options_t*>(&old_open), nullptr, &doc));
    CHECK(doc);
    // Bit 1 extends past 32-byte OldOpenOptions -> ABI mismatch.
    old_open.present_bits[0] = UINT64_C(1) << 1;
    openxml_doc_t* bad_doc{};
    CHECK(openxml_doc_open_flat_ex(env, kUnsignedFlat, sizeof(kUnsignedFlat) - 1,
                                   reinterpret_cast<const openxml_open_options_t*>(&old_open), nullptr, &bad_doc) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    CHECK(!bad_doc);

    // 3. DocInfo: full query, smaller older prefix, larger future buffer zero-fill, bad flags/reserved.
    openxml_doc_info_t info{};
    info.hdr.struct_size = sizeof(info);
    CHECK(!openxml_doc_info(doc, &info));
    CHECK(info.hdr.struct_size == sizeof(info) && info.present_bits[0] == 0x3fu && info.present_bits[1] == 0);
    // open_flat synthesizes [Content_Types].xml in the package part table.
    CHECK(info.part_count == 2 && info.session == OPENXML_SESSION_PACKAGE);
    CHECK(info.has_digital_signatures == 0 && info.encrypted == 0);
    CHECK(info.document_uid.scheme == OPENXML_DURABLE_UID_SCHEME_NONE);

    struct OldDocInfo {
        openxml_hdr_t hdr;
        uint64_t present_bits[2];
        uint64_t revision;
        uint32_t part_count;
        uint32_t session;
    };
    static_assert(sizeof(OldDocInfo) == 40);
    OldDocInfo old_info{};
    old_info.hdr.struct_size = sizeof(OldDocInfo);
    CHECK(!openxml_doc_info(doc, reinterpret_cast<openxml_doc_info_t*>(&old_info)));
    CHECK(old_info.hdr.struct_size == sizeof(OldDocInfo) && old_info.present_bits[0] == 0x7u && old_info.present_bits[1] == 0);
    CHECK(old_info.part_count == 2 && old_info.session == OPENXML_SESSION_PACKAGE);

    alignas(8) unsigned char future_buf[sizeof(openxml_doc_info_t) + 16];
    std::memset(future_buf, 0xCC, sizeof(future_buf));
    auto* future_info = reinterpret_cast<openxml_doc_info_t*>(future_buf);
    *future_info = {};
    future_info->hdr.struct_size = sizeof(future_buf);
    CHECK(!openxml_doc_info(doc, future_info));
    CHECK(future_info->hdr.struct_size == sizeof(openxml_doc_info_t));
    for (size_t i = sizeof(openxml_doc_info_t); i < sizeof(future_buf); ++i) CHECK(future_buf[i] == 0);

    // Rejecting non-zero flags/reserved/unknown bits must leave doc revision/state untouched.
    uint32_t state_before{}, state_after{};
    uint64_t rev_before{}, rev_after{};
    CHECK(!openxml_doc_state(doc, &state_before, &rev_before));
    openxml_doc_info_t bad_info{};
    bad_info.hdr.struct_size = sizeof(bad_info);
    bad_info.hdr.flags = 1;
    CHECK(openxml_doc_info(doc, &bad_info) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    bad_info.hdr.flags = 0;
    bad_info.reserved = 1;
    CHECK(openxml_doc_info(doc, &bad_info) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    bad_info.reserved = 0;
    bad_info.present_bits[0] = UINT64_C(1) << 63;
    CHECK(openxml_doc_info(doc, &bad_info) == OPENXML_ERR_UNSUPPORTED_REQUIRED);
    bad_info.present_bits[0] = 0;
    bad_info.present_bits[1] = UINT64_C(1) << 0;
    CHECK(openxml_doc_info(doc, &bad_info) == OPENXML_ERR_UNSUPPORTED_REQUIRED);
    CHECK(!openxml_doc_state(doc, &state_after, &rev_after) && state_after == state_before && rev_after == rev_before);

    // Short prefix with out-of-bounds bit checks on SessionOptions, HostFence, RenderQuery, StreamWriterOptions.
    {
        struct ShortHdrBits { openxml_hdr_t hdr; uint64_t present_bits[2]; };
        static_assert(sizeof(ShortHdrBits) == 24);
        ShortHdrBits sh{};
        sh.hdr.struct_size = sizeof(sh);
        sh.present_bits[0] = UINT64_C(1) << 0;
        openxml_session_t* s{};
        CHECK(openxml_session_attach(doc, reinterpret_cast<const openxml_session_options_t*>(&sh), &s) == OPENXML_ERR_ABI_STRUCT_MISMATCH && !s);
        openxml_host_fence_t hf{};
        hf.hdr.struct_size = 24;
        CHECK(openxml_session_check_fence(nullptr, &hf) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
        openxml_sheet_stream_writer_t* ssw{};
        openxml_str_t dummy_path{};
        dummy_path.ptr = "out.xlsx";
        dummy_path.byte_len = 8;
        CHECK(openxml_sheet_stream_writer_create(env, &dummy_path,
                  reinterpret_cast<const openxml_sheet_stream_writer_options_t*>(&sh), nullptr, &ssw) ==
              (OPENXML_ENABLE_SHEET ? OPENXML_ERR_ABI_STRUCT_MISMATCH : OPENXML_ERR_FEATURE_DISABLED));
#if OPENXML_ENABLE_SHEET
        // Per-field prefix boundary checks for openxml_sheet_stream_writer_options_t (bits 0..10).
        {
            struct FieldEnd { uint32_t bit; uint32_t end; };
            const FieldEnd writer_fields[] = {
                {0u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_writer_options_t, string_mode) + sizeof(uint32_t))},
                {1u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_writer_options_t, compression_level) + sizeof(int32_t))},
                {2u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_writer_options_t, shared_column_col0) + sizeof(uint32_t))},
                {3u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_writer_options_t, temp_dir) + sizeof(openxml_str_t))},
                {4u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_writer_options_t, max_zip_bytes) + sizeof(uint64_t))},
                {5u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_writer_options_t, max_part_bytes) + sizeof(uint64_t))},
                {6u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_writer_options_t, max_shared_string_bytes) + sizeof(uint64_t))},
                {7u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_writer_options_t, max_shared_string_count) + sizeof(uint64_t))},
                {8u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_writer_options_t, max_temp_bytes) + sizeof(uint64_t))},
                {9u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_writer_options_t, max_row_bytes) + sizeof(uint64_t))},
                {10u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_writer_options_t, max_cells_per_row) + sizeof(uint32_t))},
            };
            openxml_sheet_stream_writer_options_t w{};
            w.hdr.struct_size = 23u;
            CHECK(openxml_sheet_stream_writer_create(env, &dummy_path, &w, nullptr, &ssw) ==
                  OPENXML_ERR_ABI_STRUCT_MISMATCH && !ssw);
            for (const auto& f : writer_fields) {
                w = {};
                w.hdr.struct_size = f.end - 1u;
                w.present_bits[0] = (UINT64_C(1) << f.bit) | UINT64_C(1);
                w.string_mode = UINT32_MAX;
                CHECK(openxml_sheet_stream_writer_create(env, &dummy_path, &w, nullptr, &ssw) ==
                      OPENXML_ERR_ABI_STRUCT_MISMATCH && !ssw);
                w.hdr.struct_size = f.end;
                CHECK(openxml_sheet_stream_writer_create(env, &dummy_path, &w, nullptr, &ssw) ==
                      OPENXML_ERR_INVALID_ARGUMENT && !ssw);
            }
            w = {};
            w.hdr.struct_size = sizeof(w);
            w.present_bits[0] = UINT64_C(1) << 11;
            CHECK(openxml_sheet_stream_writer_create(env, &dummy_path, &w, nullptr, &ssw) ==
                  OPENXML_ERR_UNSUPPORTED_REQUIRED && !ssw);
            w.present_bits[0] = 0;
            w.present_bits[1] = 1;
            CHECK(openxml_sheet_stream_writer_create(env, &dummy_path, &w, nullptr, &ssw) ==
                  OPENXML_ERR_UNSUPPORTED_REQUIRED && !ssw);
        }
        // Per-field prefix boundary checks for openxml_sheet_stream_reader_options_t (bits 0..9).
        {
            struct FieldEnd { uint32_t bit; uint32_t end; };
            const FieldEnd reader_fields[] = {
                {0u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_reader_options_t, sheet_locator) + sizeof(openxml_str_t))},
                {1u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_reader_options_t, temp_dir) + sizeof(openxml_str_t))},
                {2u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_reader_options_t, max_zip_bytes) + sizeof(uint64_t))},
                {3u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_reader_options_t, max_part_bytes) + sizeof(uint64_t))},
                {4u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_reader_options_t, max_row_bytes) + sizeof(uint64_t))},
                {5u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_reader_options_t, max_shared_string_bytes) + sizeof(uint64_t))},
                {6u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_reader_options_t, max_shared_string_count) + sizeof(uint64_t))},
                {7u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_reader_options_t, max_cells_per_row) + sizeof(uint32_t))},
                {8u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_reader_options_t, start_row0) + sizeof(uint32_t))},
                {9u, static_cast<uint32_t>(offsetof(openxml_sheet_stream_reader_options_t, max_rows) + sizeof(uint32_t))},
            };
            openxml_sheet_stream_reader_t* ssr{};
            openxml_sheet_stream_reader_options_t r{};
            r.hdr.struct_size = 23u;
            CHECK(openxml_sheet_stream_reader_open(env, &dummy_path, &r, nullptr, &ssr) ==
                  OPENXML_ERR_ABI_STRUCT_MISMATCH && !ssr);
            for (const auto& f : reader_fields) {
                r = {};
                r.hdr.struct_size = f.end - 1u;
                r.present_bits[0] = (UINT64_C(1) << f.bit) | UINT64_C(1);
                r.sheet_locator.ptr = nullptr;
                r.sheet_locator.byte_len = 1u;
                CHECK(openxml_sheet_stream_reader_open(env, &dummy_path, &r, nullptr, &ssr) ==
                      OPENXML_ERR_ABI_STRUCT_MISMATCH && !ssr);
                r.hdr.struct_size = f.end;
                CHECK(openxml_sheet_stream_reader_open(env, &dummy_path, &r, nullptr, &ssr) ==
                      OPENXML_ERR_INVALID_ARGUMENT && !ssr);
            }
            r = {};
            r.hdr.struct_size = sizeof(r);
            r.present_bits[0] = UINT64_C(1) << 10;
            CHECK(openxml_sheet_stream_reader_open(env, &dummy_path, &r, nullptr, &ssr) ==
                  OPENXML_ERR_UNSUPPORTED_REQUIRED && !ssr);
            r.present_bits[0] = 0;
            r.present_bits[1] = 1;
            CHECK(openxml_sheet_stream_reader_open(env, &dummy_path, &r, nullptr, &ssr) ==
                  OPENXML_ERR_UNSUPPORTED_REQUIRED && !ssr);
        }
#endif
#if OPENXML_ENABLE_DECK
        // Per-field prefix boundary checks for openxml_slide_reader_options_t (bits 0..7).
        {
            struct FieldEnd { uint32_t bit; uint32_t end; };
            const FieldEnd slide_fields[] = {
                {0u, static_cast<uint32_t>(offsetof(openxml_slide_reader_options_t, max_zip_bytes) + sizeof(uint64_t))},
                {1u, static_cast<uint32_t>(offsetof(openxml_slide_reader_options_t, max_slide_index_bytes) + sizeof(uint64_t))},
                {2u, static_cast<uint32_t>(offsetof(openxml_slide_reader_options_t, max_relationship_bytes) + sizeof(uint64_t))},
                {3u, static_cast<uint32_t>(offsetof(openxml_slide_reader_options_t, max_slide_bytes) + sizeof(uint64_t))},
                {4u, static_cast<uint32_t>(offsetof(openxml_slide_reader_options_t, max_notes_bytes) + sizeof(uint64_t))},
                {5u, static_cast<uint32_t>(offsetof(openxml_slide_reader_options_t, start_slide0) + sizeof(uint32_t))},
                {6u, static_cast<uint32_t>(offsetof(openxml_slide_reader_options_t, max_slides) + sizeof(uint32_t))},
                {7u, static_cast<uint32_t>(offsetof(openxml_slide_reader_options_t, include_notes) + sizeof(uint8_t))},
            };
            openxml_str_t missing_pptx{};
            missing_pptx.ptr = "missing_slide_reader_fixture.pptx";
            missing_pptx.byte_len = 33u;
            openxml_slide_reader_t* sr{};
            openxml_slide_reader_options_t so{};
            so.hdr.struct_size = 23u;
            CHECK(openxml_slide_reader_open(env, &missing_pptx, &so, nullptr, &sr) ==
                  OPENXML_ERR_ABI_STRUCT_MISMATCH && !sr);
            for (const auto& f : slide_fields) {
                so = {};
                so.hdr.struct_size = f.end - 1u;
                so.present_bits[0] = UINT64_C(1) << f.bit;
                if (f.bit == 7u) so.include_notes = 99u;
                CHECK(openxml_slide_reader_open(env, &missing_pptx, &so, nullptr, &sr) ==
                      OPENXML_ERR_ABI_STRUCT_MISMATCH && !sr);
                so.hdr.struct_size = f.end;
                CHECK(openxml_slide_reader_open(env, &missing_pptx, &so, nullptr, &sr) ==
                      OPENXML_ERR_INVALID_ARGUMENT && !sr);
            }
            so = {};
            so.hdr.struct_size = sizeof(so);
            so.present_bits[0] = UINT64_C(1) << 8;
            CHECK(openxml_slide_reader_open(env, &missing_pptx, &so, nullptr, &sr) ==
                  OPENXML_ERR_UNSUPPORTED_REQUIRED && !sr);
            so.present_bits[0] = 0;
            so.present_bits[1] = 1;
            CHECK(openxml_slide_reader_open(env, &missing_pptx, &so, nullptr, &sr) ==
                  OPENXML_ERR_UNSUPPORTED_REQUIRED && !sr);
        }
#endif
#if OPENXML_ENABLE_WORD
        // Per-field prefix boundary checks for openxml_word_story_reader_options_t (bits 0..8).
        {
            struct FieldEnd { uint32_t bit; uint32_t end; };
            const FieldEnd word_fields[] = {
                {0u, static_cast<uint32_t>(offsetof(openxml_word_story_reader_options_t, part_uri) + sizeof(openxml_str_t))},
                {1u, static_cast<uint32_t>(offsetof(openxml_word_story_reader_options_t, max_zip_bytes) + sizeof(uint64_t))},
                {2u, static_cast<uint32_t>(offsetof(openxml_word_story_reader_options_t, max_relationship_bytes) + sizeof(uint64_t))},
                {3u, static_cast<uint32_t>(offsetof(openxml_word_story_reader_options_t, max_part_bytes) + sizeof(uint64_t))},
                {4u, static_cast<uint32_t>(offsetof(openxml_word_story_reader_options_t, max_paragraph_group_bytes) + sizeof(uint64_t))},
                {5u, static_cast<uint32_t>(offsetof(openxml_word_story_reader_options_t, offset) + sizeof(uint64_t))},
                {6u, static_cast<uint32_t>(offsetof(openxml_word_story_reader_options_t, limit) + sizeof(uint32_t))},
                {7u, static_cast<uint32_t>(offsetof(openxml_word_story_reader_options_t, part_index) + sizeof(uint32_t))},
                {8u, static_cast<uint32_t>(offsetof(openxml_word_story_reader_options_t, scope) + sizeof(uint32_t))},
            };
            openxml_word_story_reader_t* wsr{};
            openxml_word_story_reader_options_t wo{};
            wo.hdr.struct_size = 23u;
            CHECK(openxml_word_story_reader_open(env, &dummy_path, &wo, nullptr, &wsr) ==
                  OPENXML_ERR_ABI_STRUCT_MISMATCH && !wsr);
            for (const auto& f : word_fields) {
                wo = {};
                wo.hdr.struct_size = f.end - 1u;
                wo.present_bits[0] = (UINT64_C(1) << f.bit) | UINT64_C(1);
                wo.part_uri.ptr = nullptr;
                wo.part_uri.byte_len = 1u;
                CHECK(openxml_word_story_reader_open(env, &dummy_path, &wo, nullptr, &wsr) ==
                      OPENXML_ERR_ABI_STRUCT_MISMATCH && !wsr);
                wo.hdr.struct_size = f.end;
                CHECK(openxml_word_story_reader_open(env, &dummy_path, &wo, nullptr, &wsr) ==
                      OPENXML_ERR_INVALID_ARGUMENT && !wsr);
            }
            wo = {};
            wo.hdr.struct_size = sizeof(wo);
            wo.present_bits[0] = UINT64_C(1) << 9;
            CHECK(openxml_word_story_reader_open(env, &dummy_path, &wo, nullptr, &wsr) ==
                  OPENXML_ERR_UNSUPPORTED_REQUIRED && !wsr);
            wo.present_bits[0] = 0;
            wo.present_bits[1] = 1;
            CHECK(openxml_word_story_reader_open(env, &dummy_path, &wo, nullptr, &wsr) ==
                  OPENXML_ERR_UNSUPPORTED_REQUIRED && !wsr);
        }
#endif
        openxml_view_t* qv{};
        CHECK(!openxml_view_acquire(doc, &qv));
        openxml_result_t* qr{};
        CHECK(openxml_view_project_word_styles(qv, reinterpret_cast<const openxml_word_render_query_t*>(&sh), &qr, nullptr) ==
              (OPENXML_ENABLE_WORD ? OPENXML_ERR_ABI_STRUCT_MISMATCH : OPENXML_ERR_UNSUPPORTED_REQUIRED));
        sh.present_bits[0] = 0;
        sh.present_bits[1] = UINT64_C(1) << 0;
        CHECK(openxml_session_attach(doc, reinterpret_cast<const openxml_session_options_t*>(&sh), &s) == OPENXML_ERR_UNSUPPORTED_REQUIRED && !s);
        CHECK(openxml_view_project_word_styles(qv, reinterpret_cast<const openxml_word_render_query_t*>(&sh), &qr, nullptr) ==
              (OPENXML_ENABLE_WORD ? OPENXML_ERR_UNSUPPORTED_REQUIRED : OPENXML_ERR_UNSUPPORTED_REQUIRED));
        openxml_view_release(qv);
    }

    // Future larger command request with valid v4.0 bits must pass via prefix copy.
    {
        alignas(8) unsigned char future_cmd_buf[sizeof(openxml_cmd_package_validate_t) + 16];
        std::memset(future_cmd_buf, 0xAB, sizeof(future_cmd_buf));
        auto* fcmd = reinterpret_cast<openxml_cmd_package_validate_t*>(future_cmd_buf);
        *fcmd = {};
        fcmd->hdr.struct_size = sizeof(future_cmd_buf);
        CHECK(openxml_cmd_validate(OPENXML_OP_PACKAGE_INSPECT_VALIDATE, fcmd, sizeof(future_cmd_buf)) == OPENXML_OK);
        fcmd->hdr.abi_minor = OPENXML_ABI_MINOR + 1;
        CHECK(openxml_cmd_validate(OPENXML_OP_PACKAGE_INSPECT_VALIDATE, fcmd, sizeof(future_cmd_buf)) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    }

#if OPENXML_ENABLE_WORD
    // Short LivePatchInfo prefix passed to openxml_session_publish_patch fills only fitting bits.
    {
        openxml_session_options_t sopts{};
        sopts.hdr.struct_size = sizeof(sopts);
        openxml_session_t* sess{};
        CHECK(!openxml_session_attach(doc, &sopts, &sess));
        char sha[65]{};
        CHECK(!openxml_session_canonical_sha256(sess, sha, sizeof(sha)));
        openxml_host_fence_t fence{};
        fence.hdr.struct_size = sizeof(fence);
        fence.canonical_range_sha256.ptr = sha;
        fence.canonical_range_sha256.byte_len = 64;
        struct ShortPatchInfo {
            openxml_hdr_t hdr;
            uint64_t present_bits[2];
            uint64_t base_revision;
        };
        static_assert(sizeof(ShortPatchInfo) == 32);
        ShortPatchInfo sp{};
        sp.hdr.struct_size = sizeof(sp);
        CHECK(!openxml_session_publish_patch(sess, &fence, nullptr, nullptr,
                                             reinterpret_cast<openxml_live_patch_info_t*>(&sp),
                                             nullptr, nullptr, nullptr, nullptr));
        CHECK(sp.hdr.struct_size == sizeof(ShortPatchInfo) && sp.present_bits[0] == 0x1u && sp.present_bits[1] == 0);
        sp.present_bits[1] = 1;
        CHECK(openxml_session_publish_patch(sess, &fence, nullptr, nullptr,
                                            reinterpret_cast<openxml_live_patch_info_t*>(&sp),
                                            nullptr, nullptr, nullptr, nullptr) == OPENXML_ERR_UNSUPPORTED_REQUIRED);
        openxml_session_release(sess);
    }
#endif

    // 32-bit targets (Wasm32) must hard-reject non-zero high 4 bytes in every 8-byte pointer slot.
#if UINTPTR_MAX == 0xFFFFFFFFu
    {
        openxml_str_t dirty_str{};
        dirty_str.ptr = "word/document.xml";
        dirty_str.byte_len = 17;
        dirty_str._ptr_pad_ptr = 0xDEADBEEFu;
        openxml_blob_lease_t* lease{};
        CHECK(openxml_doc_part(doc, &dirty_str, &lease, nullptr) == OPENXML_ERR_ABI_STRUCT_MISMATCH && !lease);

        openxml_open_options_t dirty_open{};
        dirty_open.hdr.struct_size = sizeof(dirty_open);
        dirty_open.present_bits[0] = UINT64_C(1) << 1;
        dirty_open.password_provider = &dummy_password_provider;
        dirty_open._ptr_pad_password_provider = 1u;
        openxml_doc_t* dirty_doc{};
        CHECK(openxml_doc_open_zip_ex(env, kUnsignedFlat, sizeof(kUnsignedFlat) - 1, &dirty_open, nullptr, &dirty_doc) == OPENXML_ERR_ABI_STRUCT_MISMATCH && !dirty_doc);

#if OPENXML_ENABLE_WORD
        openxml_cmd_word_insert_columns_t dirty_slice{};
        dirty_slice.hdr.struct_size = sizeof(dirty_slice);
        dirty_slice.present_bits[0] = UINT64_C(1) << 1;
        dirty_slice.table_locator.ptr = "table:0";
        dirty_slice.table_locator.byte_len = 7;
        dirty_slice.col_count = 1;
        dirty_slice.initial_cell_texts._ptr_pad_ptr = 0x12345678u;
        CHECK(openxml_cmd_validate(OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, &dirty_slice, sizeof(dirty_slice)) == OPENXML_ERR_ABI_STRUCT_MISMATCH);

        openxml_cmd_word_insert_omml_t dirty_omml{};
        dirty_omml.hdr.struct_size = sizeof(dirty_omml);
        dirty_omml.anchor_locator.ptr = "p:0";
        dirty_omml.anchor_locator.byte_len = 3;
        dirty_omml._ptr_pad_tree = 1u;
        CHECK(openxml_cmd_validate(OPENXML_OP_WORD_MATH_INSERT_OMML, &dirty_omml, sizeof(dirty_omml)) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
#endif
    }
#endif

    openxml_doc_release(doc);
    doc = nullptr;

    // Signed package detection via has_digital_signatures.
    CHECK(!openxml_doc_open_flat_ex(env, kSignedFlat, sizeof(kSignedFlat) - 1, nullptr, nullptr, &doc));
    info = {};
    info.hdr.struct_size = sizeof(info);
    CHECK(!openxml_doc_info(doc, &info) && info.has_digital_signatures == 1 && info.part_count == 3);
    openxml_doc_release(doc);
    doc = nullptr;

    // Reserved password_provider & invalid OpenOptions flags/reserved.
    openxml_open_options_t open_opts{};
    open_opts.hdr.struct_size = sizeof(open_opts);
    open_opts.present_bits[0] = UINT64_C(1) << 1;
    open_opts.password_provider = &dummy_password_provider;
    CHECK(openxml_doc_open_flat_ex(env, kUnsignedFlat, sizeof(kUnsignedFlat) - 1, &open_opts, nullptr, &doc) == OPENXML_ERR_FEATURE_DISABLED && !doc);
    open_opts.present_bits[0] = UINT64_C(1) << 3;
    CHECK(openxml_doc_open_zip_ex(env, kUnsignedFlat, sizeof(kUnsignedFlat) - 1, &open_opts, nullptr, &doc) == OPENXML_ERR_UNSUPPORTED_REQUIRED && !doc);
    open_opts.present_bits[0] = 0;
    open_opts.present_bits[1] = 1;
    CHECK(openxml_doc_open_zip_ex(env, kUnsignedFlat, sizeof(kUnsignedFlat) - 1, &open_opts, nullptr, &doc) == OPENXML_ERR_UNSUPPORTED_REQUIRED && !doc);
    open_opts.present_bits[1] = 0;
    open_opts.reserved = 42;
    CHECK(openxml_doc_open_zip_ex(env, kUnsignedFlat, sizeof(kUnsignedFlat) - 1, &open_opts, nullptr, &doc) == OPENXML_ERR_ABI_STRUCT_MISMATCH && !doc);

    // 4. WordStreamWriter handle placeholder returns capability error.
    openxml_word_writer_t* writer{};
    openxml_word_writer_options_t writer_opts{};
    writer_opts.hdr.struct_size = sizeof(writer_opts);
    CHECK(openxml_word_writer_create(env, &writer_opts, &writer) == OPENXML_ERR_FEATURE_DISABLED && !writer);
    CHECK(openxml_word_writer_create(env, nullptr, &writer) == OPENXML_ERR_FEATURE_DISABLED && !writer);
    writer_opts.flags_reserved = 1;
    CHECK(openxml_word_writer_create(env, &writer_opts, &writer) == OPENXML_ERR_ABI_STRUCT_MISMATCH && !writer);
    writer_opts.flags_reserved = 0;
    writer_opts.present_bits[0] = 1;
    CHECK(openxml_word_writer_create(env, &writer_opts, &writer) == OPENXML_ERR_UNSUPPORTED_REQUIRED && !writer);
    writer_opts.present_bits[0] = 0;
    writer_opts.present_bits[1] = 1;
    CHECK(openxml_word_writer_create(env, &writer_opts, &writer) == OPENXML_ERR_UNSUPPORTED_REQUIRED && !writer);
    openxml_word_writer_release(nullptr);

    // 5. DurableUid specification validation.
    openxml_durable_uid_t uid{};
    CHECK(!openxml_durable_uid_validate(&uid));
    uid.lo = 0x12345678u;
    uid.scheme = OPENXML_DURABLE_UID_SCHEME_WORD_PARA_ID_HEX8;
    CHECK(!openxml_durable_uid_validate(&uid));
    uid.lo = 0x80000000u;
    CHECK(openxml_durable_uid_validate(&uid) == OPENXML_ERR_INVALID_ARGUMENT);
    uid.lo = 0;
    CHECK(openxml_durable_uid_validate(&uid) == OPENXML_ERR_INVALID_ARGUMENT);
    uid.lo = 1;
    uid.hi = 1;
    CHECK(openxml_durable_uid_validate(&uid) == OPENXML_ERR_INVALID_ARGUMENT);
    uid.scheme = OPENXML_DURABLE_UID_SCHEME_UUID_V4_BINARY;
    CHECK(!openxml_durable_uid_validate(&uid));
    uid.lo = 0;
    uid.hi = 0;
    CHECK(openxml_durable_uid_validate(&uid) == OPENXML_ERR_INVALID_ARGUMENT);
    uid.lo = 1;
    uid.reserved = 1;
    CHECK(openxml_durable_uid_validate(&uid) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    uid.reserved = 0;
    uid.scheme = 99;
    CHECK(openxml_durable_uid_validate(&uid) == OPENXML_ERR_INVALID_ARGUMENT);

    CHECK(!openxml_env_destroy(env) && openxml_can_unload());
    return 0;
}
} // namespace

int test_runtime() { return runtime() || reserved_abi_slots(); }
