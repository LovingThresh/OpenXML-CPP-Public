/// @file Fluent.cpp
/// @brief Exception-enabled tests for the header-only OpenXML::Fluent wrapper.

#include <openxml/fluent.hpp>
#ifdef OPENXML_RETURN_IF_ERROR
#error "fluent.hpp must not inject ErrorMacros.hpp"
#endif
#include <openxml/fluent/ErrorMacros.hpp>
#include "FluentEnvProbe.hpp"

#if !OPENXML_FLUENT_HAS_EXCEPTIONS
#error "Fluent.cpp expects exceptions enabled"
#endif

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <type_traits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr)                                                                       \
    do {                                                                                    \
        if (!(expr)) {                                                                      \
            std::fprintf(stderr, "Fluent:%d: FAILED: %s\n", __LINE__, #expr);             \
            return 1;                                                                       \
        }                                                                                   \
    } while (0)

#define REQUIRE_OK(expr)                                                                    \
    do {                                                                                    \
        const auto _ox_res = (expr);                                                        \
        if (!_ox_res.has_value()) {                                                         \
            std::fprintf(stderr, "Fluent:%d: FAILED %s: %s\n", __LINE__,                    \
                         _ox_res.error().describe().c_str(), #expr);                        \
            return 1;                                                                       \
        }                                                                                   \
    } while (0)

namespace {

using namespace openxml::fluent;

int test_raii_and_errors() {
    ErrorHandle eh;
    eh.reset();
    ErrorHandle eh2 = std::move(eh);
    eh2.reset();

    BlobLease b;
    b.reset();
    REQUIRE(b.bytes().empty());
    CancelToken ct;
    ct.reset();
    REQUIRE(!ct.is_cancelled());
    ValueTree vt;
    vt.reset();
    REQUIRE(vt.node_count() == 0);
    ReadView rv;
    rv.reset();
    Stage st;
    st.reset();
    Transaction tx;
    tx.reset();
    LiveSession ls;
    ls.reset();
    WordStoryReader wsr;
    wsr.reset();
    SheetStreamWriter ssw;
    ssw.reset();
    SheetStreamReader ssr;
    ssr.reset();
    SlideReader sr;
    sr.reset();

    EnvOptions opts;
    opts.shared_baseline(32ull * 1024 * 1024)
        .private_chunks(32ull * 1024 * 1024)
        .undo(8ull * 1024 * 1024)
        .staging(32ull * 1024 * 1024)
        .decompress(32ull * 1024 * 1024)
        .pinned_views(16ull * 1024 * 1024)
        .blob_leases(16ull * 1024 * 1024);

    auto env = unwrap(Env::create(opts));
    auto doc = unwrap(env.create_document());
    auto busy = env.destroy();
    REQUIRE(!busy && busy.error().code == OPENXML_ERR_ENV_BUSY);
    doc.reset();
    doc.reset();
    if (!env.all_budgets_zero()) {
        for (uint32_t acc = OPENXML_BUDGET_SHARED_BASELINE; acc <= OPENXML_BUDGET_BLOB_LEASES; ++acc) {
        auto bstat = env.budget(acc);
        std::fprintf(stderr, "budget[%u] used=%llu limit=%llu\n", acc,
                     static_cast<unsigned long long>(bstat ? bstat->used : 0),
                     static_cast<unsigned long long>(bstat ? bstat->limit : 0));
        }
        return 1;
    }

    // Error description formatting.
    bool caught = false;
    try {
        Status bad = std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        unwrap(std::move(bad));
    } catch (const Exception& ex) {
        caught = ex.error().is_invalid_argument() &&
                 std::string_view(ex.what()).find("INVALID_ARGUMENT") != std::string_view::npos;
    }
    REQUIRE(caught);
    REQUIRE(Env::operation_count() == 201u);
    REQUIRE(Env::operation_at(0) != nullptr);

    auto cancel = unwrap(env.create_cancel_token());
    REQUIRE(!cancel.is_cancelled());
    REQUIRE(cancel.cancel().has_value());
    REQUIRE(cancel.is_cancelled());
    cancel.reset();

    REQUIRE(env.destroy().has_value());
    REQUIRE(Env::can_unload());
    return 0;
}

#if OPENXML_ENABLE_WORD
int test_word_tx_stage_live() {
    auto env = unwrap(Env::create());
    auto doc = unwrap(env.create_word());
    REQUIRE_OK(doc.word().add_paragraph("Initial paragraph"));
    const auto base_token = unwrap(doc.borrow());
    const auto orig_xml = unwrap(doc.part("word/document.xml")).to_string();

    // Auto-rollback on destructor without commit.
    {
        auto tx = unwrap(doc.begin_tx(&base_token));
        REQUIRE(tx.word().add_paragraph("Rolled back text").has_value());
    }
    REQUIRE(unwrap(doc.revision()) == 1);
    REQUIRE(unwrap(doc.part("word/document.xml")).to_string() == orig_xml);

    // Savepoint rollback + committed Word edits.
    {
        auto tx = unwrap(doc.begin_tx(&base_token));
        REQUIRE(tx.word().add_heading(1, "Heading One").has_value());
        const auto sp = unwrap(tx.savepoint());
        REQUIRE(tx.word().add_paragraph("Discarded").has_value());
        REQUIRE(tx.rollback_to(sp).has_value());
        REQUIRE(tx.word().add_paragraph("Kept paragraph").has_value());
        REQUIRE(tx.word().add_list({"Alpha", "Beta"}, "bullet").has_value());
        REQUIRE(tx.word().add_table({{"ColA", "ColB"}, {"1", "2"}}).has_value());
        REQUIRE(tx.word().define_style("CustomNote", WordStyleOptions{
            .name = "Custom Note",
            .based_on = "Normal",
            .font = "Calibri",
            .size_pt = 11.0,
            .color_rgba8 = rgb(0x112233),
            .bold = true,
        }).has_value());
        REQUIRE_OK(tx.word().add_footnote("Kept paragraph", "Footnote text"));

        OmmlBuilder omml(OPENXML_OMML_DISPLAY_MODE_INLINE);
        omml.begin_frac(OPENXML_OMML_SLOT_ROLE_BODY)
            .run(OPENXML_OMML_SLOT_ROLE_NUM, "a")
            .run(OPENXML_OMML_SLOT_ROLE_DEN, "b")
            .end();
        REQUIRE(omml.balanced());
        REQUIRE(doc.word(&tx).insert_omml("p:0", omml).has_value());

        REQUIRE(tx.commit().has_value());
    }

    // Stale borrow token must be rejected.
    auto stale = doc.check(base_token);
    REQUIRE(!stale && stale.error().is_stale());
    auto stale_tx = doc.begin_tx(&base_token);
    REQUIRE(!stale_tx && stale_tx.error().is_stale());

    // ReadView & RenderView projections.
    auto view = unwrap(doc.acquire_view());
    {
        auto content = unwrap(doc.word().inspect_text(view));
        REQUIRE(content.pool().contains("Kept paragraph"));
        REQUIRE(!content.pool().contains("Discarded") && !content.pool().contains("Rolled back text"));
    }
    {
        auto wt = unwrap(view.project_word_text());
        REQUIRE(wt.as_word_text() != nullptr);
        auto wl = unwrap(view.project_word_layout());
        REQUIRE(wl.as_word_layout() != nullptr);
    }
    auto rep = unwrap(doc.validate());
    REQUIRE(rep.no_regressions());
    view.reset();

    // Package metadata + inspect.
    REQUIRE_OK(doc.package().batch()
        .set_core_properties("Initial title")
        .set_core_properties("Fluent Title", {}, "Author")
        .finish());
    auto mv = unwrap(doc.acquire_view());
    auto properties = unwrap(doc.package().get_core_properties(mv));
    REQUIRE(properties.pool().contains("Fluent Title"));
    properties.reset();
    auto parts = unwrap(doc.package().list_parts(mv, "word/"));
    REQUIRE(parts["parts"].child_count() > 0);
    parts.reset();
    mv.reset();

    // Stage + preview + finalize_memory.
    {
        auto tx = unwrap(doc.begin_tx());
        REQUIRE(doc.word(&tx).add_paragraph("Staged paragraph").has_value());
        openxml_publish_key_t key{};
        key.principal_id = to_str("fluent-test");
        key.session_epoch = 1;
        key.client_idempotency_key = to_str("stage-key-1");
        auto stage = unwrap(tx.stage(OPENXML_STAGE_FORMAT_ZIP, key));
        auto preview = unwrap(stage.preview());
        REQUIRE(!preview.bytes().empty());
        auto sha = unwrap(stage.sha256());
        REQUIRE(sha.size() == 64);
        auto finalized = unwrap(stage.finalize_memory());
        REQUIRE(!finalized.first.bytes().empty());
    }

    // Streaming WordStoryReader over saved temp file.
    const auto tmp = std::filesystem::temp_directory_path() / "openxml_fluent_v4_word.docx";
    REQUIRE(doc.save_zip_file(tmp).has_value());
    {
        auto reader = unwrap(WordStoryReader::open(env, tmp));
        uint32_t count = 0;
        while (true) {
            auto step = unwrap(reader.next());
            if (openxml_stream_is_story_eof(OPENXML_OK, step.first)) {
                break;
            }
            if (openxml_stream_is_paragraph(OPENXML_OK, step.first)) {
                ++count;
            }
        }
        REQUIRE(count >= 3);
    }
    std::error_code ec;
    std::filesystem::remove(tmp, ec);

    // LiveSession bridge lifecycle.
    auto live = unwrap(LiveSession::take(doc));
    const auto sha = unwrap(live.canonical_sha256());
    REQUIRE(sha.size() == 64);
    HostFence fence(sha);
    fence.host_token("host-tok-1");
    REQUIRE(live.check_fence(fence).has_value());
    auto word = live.word(HostFence(sha));
    REQUIRE_OK(word.add_paragraph("Temporary fence survived"));
    auto snapshot = live.word(fence);
    fence.expected_revision(UINT64_MAX);
    REQUIRE_OK(snapshot.add_paragraph("Original fence survived mutation"));
    auto stale_fence = live.word(fence).add_paragraph("Must not commit");
    REQUIRE(!stale_fence && stale_fence.error().code == OPENXML_ERR_HOST_FENCE_CONFLICT);
    fence = HostFence(sha);
    auto req = init_request<openxml_cmd_word_add_paragraph_t>();
    req.text = to_str("Live edit");
    set_present(req.present_bits, 2);
    REQUIRE(live.exec(fence, OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, req).has_value());
    REQUIRE(live.restrict_perms(OPENXML_SESSION_PERM_READ).has_value());
    auto denied = live.exec(fence, OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, req);
    REQUIRE(!denied && denied.error().code == OPENXML_ERR_READ_ONLY);
    REQUIRE(live.detach().has_value());
    live.reset();
    doc.reset();
    if (!env.all_budgets_zero()) {
        for (uint32_t acc = OPENXML_BUDGET_SHARED_BASELINE; acc <= OPENXML_BUDGET_BLOB_LEASES; ++acc) {
        auto bstat = env.budget(acc);
        std::fprintf(stderr, "budget[%u] used=%llu limit=%llu\n", acc,
                     static_cast<unsigned long long>(bstat ? bstat->used : 0),
                     static_cast<unsigned long long>(bstat ? bstat->limit : 0));
        }
        return 1;
    }
    return 0;
}
#endif

#if OPENXML_ENABLE_SHEET
int test_matrix_receipt_dispatch() {
    auto env = unwrap(Env::create());
    auto doc = unwrap(env.create_sheet("Sheet1"));
    const std::array cells{CellValue::number(731)};
    auto req = init_request<openxml_sheet_matrix_write_req_t>();
    req.sheet_locator = to_str("Sheet1");
    req.cells = make_slice(cells.data(), cells.size());
    req.row_count = req.col_count = 1;
    req.exec_mode = OPENXML_MATRIX_EXEC_MODE_DRY_RUN;
    constexpr auto op = OPENXML_OP_SHEET_CELLS_WRITE_MATRIX;

    struct GuardedEditResult {
        std::array<uint64_t, 4> head{0xA5A5A5A5A5A5A5A5ULL, 0xA5A5A5A5A5A5A5A5ULL,
                                     0xA5A5A5A5A5A5A5A5ULL, 0xA5A5A5A5A5A5A5A5ULL};
        Result<openxml_edit_receipt_t> value = openxml_edit_receipt_t{};
        std::array<uint64_t, 4> tail{0x5A5A5A5A5A5A5A5AULL, 0x5A5A5A5A5A5A5A5AULL,
                                     0x5A5A5A5A5A5A5A5AULL, 0x5A5A5A5A5A5A5A5AULL};
    };
    const auto sentinels_intact = [](const GuardedEditResult& g) {
        for (auto v : g.head) {
            if (v != 0xA5A5A5A5A5A5A5A5ULL) return false;
        }
        for (auto v : g.tail) {
            if (v != 0x5A5A5A5A5A5A5A5AULL) return false;
        }
        return true;
    };

    // Prove the request reaches the matrix handler with a correctly sized receipt.
    auto receipt = init_request<openxml_matrix_write_receipt_t>();
    REQUIRE(openxml_sheet_write_matrix(doc.get(), nullptr, &req, &receipt, nullptr, nullptr) == OPENXML_OK);
    REQUIRE(receipt.hdr.struct_size == sizeof(receipt));
    const auto before = unwrap(doc.revision());

    // Generic op_id exec overloads must reject matrix receipts without touching adjacent stack state.
    GuardedEditResult doc_guard;
    doc_guard.value = doc.exec(op, req);
    REQUIRE(!doc_guard.value && doc_guard.value.error().code == OPENXML_ERR_INVALID_ARGUMENT);
    REQUIRE(sentinels_intact(doc_guard));

    req.exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC;
    {
        auto tx = unwrap(doc.begin_tx());
        GuardedEditResult tx_guard;
        tx_guard.value = tx.exec(op, req);
        REQUIRE(!tx_guard.value && tx_guard.value.error().code == OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(sentinels_intact(tx_guard));
        REQUIRE_OK(tx.commit());
    }
    REQUIRE(unwrap(doc.revision()) == before);

    // Typed matrix exec overloads: dry-run, atomic success, and execution failure across all entry points.
    auto missing_req = req;
    missing_req.sheet_locator = to_str("MissingSheet");
    missing_req.exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC;

    req.exec_mode = OPENXML_MATRIX_EXEC_MODE_DRY_RUN;
    const auto doc_dry = unwrap(doc.exec(req));
    REQUIRE(doc_dry.processed == 1 && doc_dry.revision == before);
    REQUIRE(unwrap(doc.revision()) == before);
    const auto doc_fail = doc.exec(missing_req);
    REQUIRE(!doc_fail && unwrap(doc.revision()) == before);

    req.exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC;
    const auto doc_ok = unwrap(doc.exec(req));
    REQUIRE(doc_ok.processed == 1 && doc_ok.revision == before + 1);

    const std::array tx_cells{CellValue::number(732)};
    auto tx_req = req;
    tx_req.cells = make_slice(tx_cells.data(), tx_cells.size());
    {
        auto tx = unwrap(doc.begin_tx());
        tx_req.exec_mode = OPENXML_MATRIX_EXEC_MODE_DRY_RUN;
        const auto tx_dry = unwrap(tx.exec(tx_req));
        REQUIRE(tx_dry.processed == 1);
        const auto tx_fail = tx.exec(missing_req);
        REQUIRE(!tx_fail);
    }
    REQUIRE(unwrap(doc.revision()) == before + 1);
    {
        auto tx = unwrap(doc.begin_tx());
        tx_req.exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC;
        const auto tx_ok = unwrap(tx.exec(tx_req));
        REQUIRE(tx_ok.processed == 1);
        REQUIRE_OK(tx.commit());
    }
    REQUIRE(unwrap(doc.revision()) == before + 2);

    const std::array builder_cells{CellValue::number(733)};
    auto builder_dry = unwrap(doc.sheet().matrix("Sheet1").start(0, 0).mode(OPENXML_MATRIX_EXEC_MODE_DRY_RUN)
                                  .cells(1, 1, builder_cells).exec());
    REQUIRE(builder_dry.processed == 1 && builder_dry.revision == before + 2);
    const auto written = unwrap(doc.sheet().matrix("Sheet1").start(0, 0).cells(1, 1, builder_cells).exec());
    REQUIRE(written.processed == 1 && written.revision == before + 3);
    auto saved = unwrap(doc.save_zip());
    auto reopened = unwrap(env.open_zip(saved.bytes()));
    auto view = unwrap(reopened.acquire_view());
    auto persisted = unwrap(reopened.sheet().read_matrix(view, "Sheet1", 0, 0, 1, 1));
    REQUIRE(persisted["rows"][0][0].try_double() == 733.0);

    auto live = unwrap(LiveSession::take(doc));
    HostFence fence(unwrap(live.canonical_sha256()));
    REQUIRE_OK(live.check_fence(fence));
    GuardedEditResult live_guard;
    live_guard.value = live.exec(fence, op, req);
    REQUIRE(!live_guard.value && live_guard.value.error().code == OPENXML_ERR_INVALID_ARGUMENT);
    REQUIRE(sentinels_intact(live_guard));
    REQUIRE(unwrap(live.info()).doc_revision == written.revision);

    const std::array live_cells{CellValue::number(734)};
    auto live_req = req;
    live_req.cells = make_slice(live_cells.data(), live_cells.size());
    live_req.exec_mode = OPENXML_MATRIX_EXEC_MODE_DRY_RUN;
    const auto live_dry = unwrap(live.exec(fence, live_req));
    REQUIRE(live_dry.processed == 1 && live_dry.revision == written.revision);
    const auto live_fail = live.exec(fence, missing_req);
    REQUIRE(!live_fail && unwrap(live.info()).doc_revision == written.revision);

    HostFence commit_fence(unwrap(live.canonical_sha256()));
    live_req.exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC;
    const auto live_ok = unwrap(live.exec(commit_fence, live_req));
    REQUIRE(live_ok.processed == 1 && live_ok.revision == written.revision + 1);
    REQUIRE(unwrap(live.info()).doc_revision == written.revision + 1);

    // HostFence copy, assign, move, and chained-temporary rebinding with short and long tokens.
    const std::string cur_sha = unwrap(live.canonical_sha256());
    for (const std::string& tok : {std::string("v1"), std::string(128, 'T')}) {
        HostFence chained = HostFence(cur_sha).host_token(tok).expected_revision(written.revision + 1);
        REQUIRE(to_sv(chained.raw()->canonical_range_sha256) == cur_sha);
        REQUIRE(to_sv(chained.raw()->host_revision_token) == tok);
        HostFence copied(chained);
        HostFence assigned("0000000000000000000000000000000000000000000000000000000000000000");
        assigned = copied;
        HostFence moved(std::move(copied));
        HostFence move_assigned("1111111111111111111111111111111111111111111111111111111111111111");
        move_assigned = std::move(moved);
        REQUIRE(to_sv(assigned.raw()->canonical_range_sha256) == cur_sha);
        REQUIRE(to_sv(assigned.raw()->host_revision_token) == tok);
        REQUIRE(to_sv(move_assigned.raw()->canonical_range_sha256) == cur_sha);
        REQUIRE(to_sv(move_assigned.raw()->host_revision_token) == tok);
        REQUIRE_OK(live.sync_fence(chained));
        REQUIRE_OK(live.check_fence(assigned));
        REQUIRE_OK(live.check_fence(move_assigned));
        live_req.exec_mode = OPENXML_MATRIX_EXEC_MODE_DRY_RUN;
        const auto dry_f = unwrap(live.exec(move_assigned, live_req));
        REQUIRE(dry_f.processed == 1);

        auto deferred = live.sheet(HostFence(cur_sha).host_token(tok)).matrix("Sheet1");
        deferred.mode(OPENXML_MATRIX_EXEC_MODE_DRY_RUN).cells(1, 1, live_cells);
        auto deferred_copy = deferred;
        REQUIRE(unwrap(deferred_copy.exec()).processed == 1);
        REQUIRE(deferred.exec_detailed().ok());
    }
    return 0;
}

int test_sheet_batch_edits() {
    auto env = unwrap(Env::create());
    auto doc = unwrap(env.create_sheet("Original"));
    auto sheet = doc.sheet();
    REQUIRE_OK(sheet.append_rows("Original", {{"North", "100"}}));
    REQUIRE_OK(sheet.add_sheet("Report"));
    REQUIRE_OK(sheet.append_rows("Report", {{"North", "Report value"}}));
    auto report = sheet.batch(std::string("Report"));
    REQUIRE_OK(report.copy_range("A1:B1", "D1")
                     .replace_text("North", "West", "D1:E1", true, true)
                     .configure_print("a4", "landscape", 1, 0)
                     .protect_sheet("pw")
                     .finish());
    {
        auto view = unwrap(doc.acquire_view());
        auto source = unwrap(sheet.read_matrix(view, "Original", 0, 0, 1, 2));
        auto result = unwrap(sheet.read_matrix(view, "Report", 0, 0, 1, 5));
        REQUIRE(source["rows"][0][0].text() == "North");
        REQUIRE(result["rows"][0][0].text() == "North");
        REQUIRE(result["rows"][0][3].text() == "West");
        REQUIRE(result["rows"][0][4].text() == "Report value");
    }

    auto failed = sheet.batch("Original")
        .replace_text("North", "East")
        .copy_range("A1:B1", "A0")
        .replace_text("East", "Skipped")
        .finish();
    REQUIRE(!failed && failed.error().is_invalid_argument());
    REQUIRE(failed.error().detail.batch_step == 2);
    REQUIRE(failed.error().detail.batch_method == "copy_range");
    REQUIRE(failed.error().describe().contains("step=2, method=copy_range"));
    auto view = unwrap(doc.acquire_view());
    auto result = unwrap(sheet.read_matrix(view, "Original", 0, 0, 1, 1));
    REQUIRE(result["rows"][0][0].text() == "East");
    return 0;
}

int test_sheet_and_stream() {
    auto env = unwrap(Env::create());
    auto doc = unwrap(env.create_sheet("Sheet1"));

    const std::array<openxml_cell_value_t, 4> cells{
        CellValue::text("Item"), CellValue::text("Value"),
        CellValue::text("Widgets"), CellValue::number(42.5),
    };
    const auto mr = unwrap(doc.sheet().matrix("Sheet1").anchor("A1").cells(2, 2, cells).exec());
    REQUIRE(mr.processed == 4);
    REQUIRE(doc.sheet().set_formula("Sheet1", "B3", "B2*2").has_value());
    REQUIRE(doc.sheet().calculate("Sheet1").has_value());
    REQUIRE(doc.sheet().set_number_format("Sheet1", "B2:B3", "0.00").has_value());
    REQUIRE(doc.sheet().freeze_panes("Sheet1", 1, 0).has_value());
    REQUIRE(doc.sheet().add_table("Sheet1", "A1:B2", "ItemsTable").has_value());

    // Parity check against pure C ABI openxml_sheet_read_matrix.
    {
        auto view = unwrap(doc.acquire_view());
        auto fluent_mat = unwrap(doc.sheet().read_matrix(view, "Sheet1", 0, 0, 3, 2));
        openxml_result_t* c_raw = nullptr;
        const auto rc = openxml_sheet_read_matrix(view.get(), to_str("Sheet1"), 0, 0, 3, 2, &c_raw, nullptr);
        REQUIRE(rc == OPENXML_OK && c_raw != nullptr);
        ValueTree c_mat(c_raw, env.anchor());
        REQUIRE(fluent_mat.node_count() == c_mat.node_count());
        REQUIRE(fluent_mat.pool() == c_mat.pool());
        auto formula = unwrap(doc.sheet().read_cell(view, "Sheet1", "B3"));
        REQUIRE(formula.kind == OPENXML_CELL_VALUE_KIND_FORMULA);
        REQUIRE(formula.formula == "B2*2" && !formula.text.empty() && formula.number_value == 85.0);
        REQUIRE(!doc.sheet().read_cell(view, "Sheet1", "A0"));
        REQUIRE(unwrap(doc.validate()).no_regressions());
    }
    doc.reset();

    // Streaming XLSX write + read round-trip.
    const auto tmp = std::filesystem::temp_directory_path() / "openxml_fluent_v4_stream.xlsx";
    {
        auto writer = unwrap(SheetStreamWriter::create(env, tmp));
        REQUIRE(writer.begin_sheet("Data").has_value());
        const std::array<openxml_cell_value_t, 2> r1{CellValue::text("K"), CellValue::number(100)};
        const std::array<openxml_cell_value_t, 2> r2{CellValue::text("V"), CellValue::number(200)};
        REQUIRE(writer.write_row(r1).has_value());
        REQUIRE(writer.write_row(r2).has_value());
        REQUIRE(writer.end_sheet().has_value());
        const auto stats = unwrap(writer.finish());
        REQUIRE(stats.rows_processed == 2);
    }
    {
        auto reader = unwrap(SheetStreamReader::open(env, tmp));
        uint64_t rows = 0;
        while (true) {
            auto step = unwrap(reader.next_row());
            if (openxml_stream_is_eof(OPENXML_OK, step.first)) {
                break;
            }
            if (openxml_stream_is_row(OPENXML_OK, step.first)) {
                ++rows;
            }
        }
        REQUIRE(rows == 2);
    }
    std::error_code ec;
    std::filesystem::remove(tmp, ec);
    if (!env.all_budgets_zero()) {
        for (uint32_t acc = OPENXML_BUDGET_SHARED_BASELINE; acc <= OPENXML_BUDGET_BLOB_LEASES; ++acc) {
        auto bstat = env.budget(acc);
        std::fprintf(stderr, "budget[%u] used=%llu limit=%llu\n", acc,
                     static_cast<unsigned long long>(bstat ? bstat->used : 0),
                     static_cast<unsigned long long>(bstat ? bstat->limit : 0));
        }
        return 1;
    }
    return 0;
}
#endif

#if OPENXML_ENABLE_DECK
int test_deck_batch_edits() {
    auto env = unwrap(Env::create());
    auto doc = unwrap(env.create_deck());
    auto deck = doc.deck();
    REQUIRE_OK(deck.add_slides(2, "blank"));
    REQUIRE_OK(deck.set_slide_notes("slide:0", "Original"));
    REQUIRE_OK(deck.set_slide_notes("slide:1", "Other"));

    // Each step resolves the bound index anew. After the move the duplicate
    // occupies index zero, so deletion must leave the original at index one.
    REQUIRE_OK(deck.batch("slide:0").duplicate_slide().move_slide(2).delete_slide().finish());
    {
        auto view = unwrap(doc.acquire_view());
        auto pres = unwrap(view.project_deck_presentation());
        REQUIRE(pres.as_deck_presentation() && pres.as_deck_presentation()->slide_count == 2);
        auto other = unwrap(deck.inspect_slide(view, "slide:0"));
        auto original = unwrap(deck.inspect_slide(view, "slide:1"));
        REQUIRE(other["notes"].text() == "Other");
        REQUIRE(original["notes"].text() == "Original");
    }

    const std::array<std::string_view, 2> cards{"name:First", "name:Second"};
    REQUIRE_OK(deck.batch("slide:1")
        .add_shape("rect", make_bounds_in(1, 1, 2, 1), "First", "A")
        .add_shape("rect", make_bounds_in(3, 2, 2, 1), "Second", "B")
        .align_shapes(cards, "left")
        .set_shape_hyperlink("name:First", "https://example.org", "Open")
        .set_shape_zorder("name:First", OPENXML_DECK_ACTION_SET_SHAPE_ZORDER_BRING_TO_FRONT)
        .add_comment("Review the figures", "Reviewer")
        .add_table(make_bounds_in(1, 4, 4, 2), {{"Name", "Amount"}, {"Old row", "10"}})
        .finish());
    std::string table_id;
    {
        auto view = unwrap(doc.acquire_view());
        auto slide = unwrap(deck.inspect_slide(view, "slide:1"));
        REQUIRE(slide["comments"][0]["text"].text() == "Review the figures");
        const auto shapes = slide["shapes"];
        REQUIRE(shapes[0]["name"].text() == "Second");
        REQUIRE(shapes[1]["name"].text() == "First");
        REQUIRE(shapes[0]["bounds"]["x_emu"].integer() == in_to_emu(1));
        REQUIRE(shapes[1]["bounds"]["x_emu"].integer() == in_to_emu(1));
        REQUIRE(shapes[2]["type"].text() == "table");
        table_id = std::to_string(shapes[2]["shape_id"].integer());
    }
    REQUIRE_OK(deck.batch("slide:1")
        .insert_table_rows(table_id, 2, {{"Replacement row", "42"}})
        .delete_table_rows(table_id, 1)
        .finish());
    auto failed = deck.batch("slide:1")
        .set_slide_notes("Saved before error")
        .align_shapes(cards, "invalid")
        .delete_slide()
        .finish();
    REQUIRE(!failed && failed.error().is_invalid_argument());
    REQUIRE(failed.error().detail.batch_step == 2);
    REQUIRE(failed.error().detail.batch_method == "align_shapes");
    REQUIRE(failed.error().describe().contains("step=2, method=align_shapes"));
    auto view = unwrap(doc.acquire_view());
    auto slide = unwrap(deck.inspect_slide(view, "slide:1"));
    REQUIRE(slide["notes"].text() == "Saved before error");
    auto text = unwrap(deck.read_text(view, "slide:1"));
    REQUIRE(text["text"].text().contains("Replacement row"));
    REQUIRE(!text["text"].text().contains("Old row"));
    return 0;
}

int test_deck_and_stream() {
    auto env = unwrap(Env::create());
    auto doc = unwrap(env.create_deck());
    REQUIRE_OK(doc.deck().add_slide("blank"));
    REQUIRE_OK(doc.deck().set_slide_background_color("slide:0", rgb(0xFAFAFC)));
    const auto box = make_bounds_in(0.5, 0.5, 3.2, 0.85);
    REQUIRE_OK(doc.deck().add_text_box("slide:0", box, "Fluent Box", "Box1"));
    REQUIRE_OK(doc.deck().add_shape("slide:0", "rect", make_bounds_in(0.5, 1.6, 2.2, 1.1), "Rect1", "Shape"));
    REQUIRE_OK(doc.deck().set_shape_fill_solid("name:Rect1", "#2255AA", 85.0));
    REQUIRE_OK(doc.deck().set_slide_notes("slide:0", "Presenter note"));
    REQUIRE_OK(doc.deck().set_transition("slide:0", "fade", "fast"));
    REQUIRE_OK(doc.deck().add_comment("slide:0", "Looks good", "Reviewer"));
    REQUIRE_OK(doc.deck().add_slide("blank"));

    {
        auto view = unwrap(doc.acquire_view());
        auto text = unwrap(doc.deck().read_text(view, "slide:0"));
        REQUIRE(text["text"].text().contains("Fluent Box"));
        auto slide = unwrap(doc.deck().inspect_slide(view, "slide:0"));
        REQUIRE(slide["notes"].text().contains("Presenter note"));
        bool found = false;
        for (auto shape : slide["shapes"].children()) {
            if (shape["name"].text() == "Rect1") {
                REQUIRE(shape["fill"]["color"].text() == "2255AA");
                REQUIRE(shape["fill"]["alpha_pct100k"].integer() == 85000);
                found = true;
            }
        }
        REQUIRE(found);
        auto layouts = unwrap(doc.deck().list_layouts(view));
        REQUIRE(layouts["layouts"].child_count() > 0);
        auto theme = unwrap(doc.deck().inspect_theme(view));
        REQUIRE(theme["slide_size"]["width_emu"].integer() > 0);
        auto pres = unwrap(view.project_deck_presentation());
        REQUIRE(pres.as_deck_presentation() != nullptr);
        auto slide_v = unwrap(view.project_deck_slide(0));
        REQUIRE(slide_v.as_deck_slide() != nullptr);
        REQUIRE(unwrap(doc.validate()).no_regressions());
    }

    const auto tmp = std::filesystem::temp_directory_path() / "openxml_fluent_v4_deck.pptx";
    REQUIRE(doc.save_zip_file(tmp).has_value());
    {
        auto reader = unwrap(SlideReader::open(env, tmp));
        uint32_t slides = 0;
        while (true) {
            auto step = unwrap(reader.next());
            if (openxml_stream_is_slide_eof(OPENXML_OK, step.first)) {
                break;
            }
            if (openxml_stream_is_slide(OPENXML_OK, step.first)) {
                ++slides;
            }
        }
        REQUIRE(slides == 2);
    }
    std::error_code ec;
    std::filesystem::remove(tmp, ec);
    doc.reset();
    if (!env.all_budgets_zero()) {
        for (uint32_t acc = OPENXML_BUDGET_SHARED_BASELINE; acc <= OPENXML_BUDGET_BLOB_LEASES; ++acc) {
        auto bstat = env.budget(acc);
        std::fprintf(stderr, "budget[%u] used=%llu limit=%llu\n", acc,
                     static_cast<unsigned long long>(bstat ? bstat->used : 0),
                     static_cast<unsigned long long>(bstat ? bstat->limit : 0));
        }
        return 1;
    }
    return 0;
}
#endif

#if OPENXML_ENABLE_SHEET
int test_matrix_exec_detailed_and_env_lifetime() {
    {
        auto env = unwrap(Env::create());
        auto doc = unwrap(env.create_sheet("Sheet1"));
        auto builder = doc.sheet().matrix("sheet:0");
        {
            std::string text(80, 'm');
            std::vector cells{CellValue::text(text), CellValue::formula("1+2")};
            builder.cells(1, 2, cells);
            cells.clear();
            text.assign(300, 'q');
        }
        REQUIRE(builder.exec_detailed().ok());
        auto copy = builder;
        builder.cells(1, 1, std::array{CellValue::text(std::string("short"))});
        auto moved = std::move(copy);
        REQUIRE(unwrap(moved.start(1, 0).exec()).processed == 2);
        auto small = std::move(builder);
        REQUIRE(small.start(2, 0).exec_detailed().ok());
        std::array borrowed{CellValue::number(1)};
        small.start(3, 0).borrowed_cells(1, 1, borrowed);
        borrowed[0] = CellValue::number(734);
        REQUIRE(unwrap(small.exec()).processed == 1);
        auto zip = unwrap(doc.save_zip());
        auto reopened = unwrap(env.open_zip(zip.bytes()));
        auto view = unwrap(reopened.acquire_view());
        auto matrix = unwrap(reopened.sheet().read_matrix(view, "Sheet1", 0, 0, 4, 2));
        const auto rows = matrix["rows"];
        REQUIRE(rows[0][0].text() == std::string(80, 'm'));
        REQUIRE(rows[1][0].text() == rows[0][0].text());
        REQUIRE(rows[1][1].text().contains("1+2"));
        REQUIRE(rows[2][0].text() == "short");
        REQUIRE(rows[3][0].try_double() == 734.0);
    }
    // 1. MatrixWriteBuilder::exec_detailed() preserves partial incremental commits.
    {
        auto env = unwrap(Env::create());
        auto doc = unwrap(env.create_sheet("Sheet1"));
        const uint64_t rev0 = unwrap(doc.revision());

        // Preflight failure (bad anchor) leaves no receipt and does not bump revision.
        const std::array ok_cells{CellValue::number(11)};
        const auto pre_bad = doc.sheet().matrix("sheet:0").anchor("BADREF").cells(1, 1, ok_cells).exec_detailed();
        REQUIRE(!pre_bad.ok() && !pre_bad.has_receipt && !pre_bad.partial_commit());
        REQUIRE(unwrap(doc.revision()) == rev0);

        // Seed A1=10, B1=true so we can verify atomic vs incremental reopen state.
        const std::array seed_cells{CellValue::number(10), CellValue::boolean(true)};
        const auto seed = doc.sheet().matrix("sheet:0").start(0, 0).cells(1, 2, seed_cells).exec_detailed();
        REQUIRE(seed.ok() && seed.has_receipt && seed.receipt.processed == 2);
        const uint64_t rev_seed = unwrap(doc.revision());

        // Invalid second cell: bool_val = 2.
        std::array bad_cells{CellValue::number(99), CellValue::boolean(false)};
        bad_cells[1].bool_val = 2u;

        // (a) Atomic mode: has_receipt, processed=0, failed_index0=1, revision & cells unchanged.
        const auto atom = doc.sheet().matrix("sheet:0").start(0, 0)
                              .mode(OPENXML_MATRIX_EXEC_MODE_ATOMIC)
                              .cells(1, 2, bad_cells).exec_detailed();
        REQUIRE(!atom.ok() && atom.has_receipt && !atom.partial_commit());
        REQUIRE(atom.receipt.processed == 0 && atom.receipt.failed_index0 == 1);
        REQUIRE(unwrap(doc.revision()) == rev_seed);
        {
            auto z = unwrap(doc.save_zip());
            auto re = unwrap(env.open_zip(z.bytes()));
            auto view = unwrap(re.acquire_view());
            auto matrix = unwrap(re.sheet().read_matrix(view, "Sheet1", 0, 0, 1, 2));
            REQUIRE(matrix["rows"][0][0].try_double() == 10.0);
            REQUIRE(matrix["rows"][0][1].is_bool() && matrix["rows"][0][1].boolean());
        }

        // (b) Incremental mode inside explicit tx: rolled back as a unit.
        {
            auto tx = unwrap(doc.begin_tx());
            const auto inc_tx = doc.sheet(&tx).matrix("sheet:0").start(0, 0)
                                    .mode(OPENXML_MATRIX_EXEC_MODE_INCREMENTAL)
                                    .cells(1, 2, bad_cells).exec_detailed();
            REQUIRE(!inc_tx.ok() && inc_tx.has_receipt && !inc_tx.partial_commit());
            REQUIRE(inc_tx.receipt.processed == 0 && inc_tx.receipt.failed_index0 == 1);
            REQUIRE(unwrap(doc.revision()) == rev_seed);
        }

        // (c) Incremental mode outside tx: partial commit of A1=99 while B1 stays unchanged.
        const auto inc = doc.sheet().matrix("sheet:0").start(0, 0)
                             .mode(OPENXML_MATRIX_EXEC_MODE_INCREMENTAL)
                             .cells(1, 2, bad_cells).exec_detailed();
        REQUIRE(!inc.ok() && inc.has_receipt && inc.partial_commit());
        REQUIRE(inc.receipt.processed == 1 && inc.receipt.failed_index0 == 1);
        REQUIRE(inc.receipt.revision == unwrap(doc.revision()));
        REQUIRE(inc.receipt.revision > rev_seed);
        {
            auto z = unwrap(doc.save_zip());
            auto re = unwrap(env.open_zip(z.bytes()));
            auto view = unwrap(re.acquire_view());
            auto matrix = unwrap(re.sheet().read_matrix(view, "Sheet1", 0, 0, 1, 2));
            REQUIRE(matrix["rows"][0][0].try_double() == 99.0);
            REQUIRE(matrix["rows"][0][1].is_bool() && matrix["rows"][0][1].boolean());
        }
    }

    // 2. Document and ReadView outliving local Env keep it alive until final handle drops.
    {
        auto make_orphan_doc_and_view = [&]() -> std::pair<Document, ReadView> {
            auto local_env = unwrap(Env::create());
            auto d = unwrap(local_env.create_sheet("Sheet1"));
            auto v = unwrap(d.acquire_view());
            return {std::move(d), std::move(v)};
        };
        auto [d, v] = make_orphan_doc_and_view();
        REQUIRE(!Env::can_unload());
        auto xml = unwrap(v.part("/xl/worksheets/sheet1.xml"));
        REQUIRE(xml.as_string_view().find("worksheet") != std::string_view::npos);
        REQUIRE(unwrap(d.revision()) == 0);
        xml.reset();
        v.reset();
        d.reset();
        REQUIRE(Env::can_unload());
    }

    // 3. Move-assigning over a busy Env does not strand or leak the previous Env.
    {
        auto e1 = unwrap(Env::create());
        auto d1 = unwrap(e1.create_sheet("Sheet1"));
        auto e2 = unwrap(Env::create());
        e1 = std::move(e2);
        REQUIRE(!Env::can_unload());
        REQUIRE(!unwrap(d1.part("/xl/worksheets/sheet1.xml")).to_string().empty());
        d1.reset();
        e1.reset();
        REQUIRE(Env::can_unload());
    }

    // 4. Explicit Env::destroy() reports OPENXML_ERR_ENV_BUSY and retains handle for retry.
    {
        auto e = unwrap(Env::create());
        auto d = unwrap(e.create_sheet("Sheet1"));
        const auto busy = e.destroy();
        REQUIRE(!busy && busy.error().code == OPENXML_ERR_ENV_BUSY);
        REQUIRE(e.get() != nullptr);
        d.reset();
        REQUIRE_OK(e.destroy());
        REQUIRE(e.get() == nullptr);
        REQUIRE(Env::can_unload());
    }
    return 0;
}

int test_checked_dispatch() {
    auto env = throwing::Env::create();
    auto doc = env.create_sheet("Data");
    doc.sheet().matrix("Data").cells(1, 2, {CellValue::number(1), CellValue::number(2)}).exec();
    const auto before = doc.revision();
    auto rows = init_request<openxml_cmd_sheet_delete_rows_t>();
    rows.sheet_locator = to_str("Data");
    rows.index_row0 = 0;
    rows.count = 1;
    for (auto bit : {0u, 1u, 2u}) set_present(rows.present_bits, bit);
    constexpr auto wrong = OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS;
    static_assert(sizeof(rows) == sizeof(openxml_cmd_sheet_delete_columns_t));
    const auto invalid = [](const auto& result) {
        return !result && result.error().is_invalid_argument();
    };
    REQUIRE(invalid(doc.expected().exec(wrong, rows)));
    REQUIRE(invalid(doc.sheet().expected().exec(wrong, rows)));
    REQUIRE(invalid(doc.package().expected().exec(wrong, rows)));
    REQUIRE(invalid(doc.expected().exec(wrong, 123u)));
    {
        auto tx = doc.begin_tx();
        REQUIRE(invalid(tx.expected().exec(wrong, rows)));
        tx.rollback();
    }
    {
        auto view = doc.acquire_view();
        REQUIRE(invalid(view.expected().exec(OPENXML_OP_SHEET_CELLS_READ_RANGE, rows)));
        auto query = init_request<openxml_cmd_sheet_inspect_styles_t>();
        auto styles = view.exec(query);
        REQUIRE(styles["styles"].is_array() && styles["scope"].text() == "workbook");
        REQUIRE(invalid(doc.expected().exec(OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES, query)));
    }
    try {
        doc.exec(wrong, rows);
        REQUIRE(false);
    } catch (const Exception& ex) {
        REQUIRE(ex.error().is_invalid_argument());
    }
    REQUIRE(doc.revision() == before);
    auto live = throwing::LiveSession::take(doc);
    HostFence fence(live.canonical_sha256());
    REQUIRE(invalid(live.expected().exec(fence, wrong, rows)));
    REQUIRE(live.info().doc_revision == before);
    live.detach();
    return 0;
}

int test_throwing_matrix_failure() {
    auto env = throwing::Env::create();
    auto doc = env.create_sheet("Data");
    auto sheet = doc.sheet();
    try {
        sheet.matrix("Data").anchor("BADREF").cells(1, 1, {CellValue::number(10)}).exec();
        REQUIRE(false);
    } catch (const throwing::MatrixException& ex) {
        REQUIRE(ex.error().is_invalid_argument() && !ex.outcome().has_receipt);
    }
    std::array cells{CellValue::number(99), CellValue::boolean(false)};
    cells[1].bool_val = 2;
    try {
        sheet.matrix("Data").mode(OPENXML_MATRIX_EXEC_MODE_INCREMENTAL).cells(1, 2, cells).exec();
        REQUIRE(false);
    } catch (const throwing::MatrixException& ex) {
        REQUIRE(ex.outcome().partial_commit());
        REQUIRE(ex.outcome().receipt.processed == 1 && ex.outcome().receipt.failed_index0 == 1);
    }
    auto view = doc.acquire_view();
    auto cell = sheet.read_cell(view, "Data", "A1");
    REQUIRE(cell.kind == OPENXML_CELL_VALUE_KIND_NUMBER && cell.number_value == 99.0);
    return 0;
}
#endif

template <typename T>
concept BorrowsTemporaryRoot = requires(T tree) { std::move(tree).root(); };
template <typename T>
concept BorrowsTemporaryKey = requires(T tree) { std::move(tree)["rows"]; };
template <typename T>
concept BorrowsTemporaryPool = requires(T builder) { std::move(builder).view(); };
template <typename T>
concept BorrowsTemporaryBytes = requires(T lease) { std::move(lease).bytes(); };
static_assert(!BorrowsTemporaryRoot<ValueTree> && !BorrowsTemporaryKey<ValueTree>);
static_assert(!BorrowsTemporaryPool<NodePoolBuilder> && !BorrowsTemporaryBytes<BlobLease>);
static_assert(pt_to_pt100(12.25) == 1225 && pt_to_emu(-0.5) == -6350);
static_assert(cm_to_emu(2.54) == in_to_emu(1.0));
static_assert(pt_to_pt100(1e100) == INT32_MIN && in_to_emu(-1e100) == INT64_MIN);

int test_value_tree_child_lookup_index() {
    ValueTree empty;
    REQUIRE(!empty.root() && !empty["missing"] && !empty.node_at(0));
    REQUIRE(empty.children(0).empty() && empty.child_count(UINT32_MAX) == 0);
    REQUIRE(!empty.nth_child(0, 0) && !empty["missing"][0].try_double());
    openxml_value_node_t malformed{};
    malformed.key_offset = malformed.text_offset = UINT32_MAX - 2;
    malformed.key_len = malformed.text_len = 8;
    ValueNodeView bad{&malformed, "12345678", nullptr, 0};
    REQUIRE(bad.key().empty() && bad.text().empty());

    // Node zero is the root. Siblings are deliberately interleaved, and a
    // forward parent reference exercises nodes stored before their parent.
    for (const auto count : {9u, 31u, 32u, 33u, 64u, 1024u}) {
        NodePoolBuilder pool;
        auto root = pool.add_object();
        auto a = pool.add_object(root, "A");
        auto b = pool.add_object(root, "B");
        pool.add_integer(a, 7, "x");
        pool.add_text(b, "other", "x");
        pool.add_integer(a, 8, "x");
        pool.add_null(a);
        pool.add_bool(8, true, "earlier");
        pool.add_object(root, "C");
        for (uint32_t i = 9; i < count; ++i) pool.add_integer(root, i, std::to_string(i));
        auto tree = std::move(pool).build();
        REQUIRE(tree.node_count() == count);
        REQUIRE(tree["A"]["x"].integer() == 7 && tree["B"]["x"].text() == "other");
        REQUIRE(tree["A"].child_count() == 3 && tree["A"].children().size() == 3);
        REQUIRE(tree["A"][1].integer() == 8 && tree["A"][2].is_null() && tree["A"][2].valid());
        REQUIRE(tree["A"][""].valid() && !tree["A"][3] && !tree["A"]["absent"]);
        REQUIRE(tree["C"][0].boolean() && tree["C"]["earlier"].boolean());
        REQUIRE(tree.root().child_count() == count - 6);
        REQUIRE(!tree.node_at(count) && !tree.find_child(UINT32_MAX, ""));
        REQUIRE(!tree.nth_child(count, 0) && tree.children(count).empty());
        for (uint32_t i = 9; i < count; ++i) REQUIRE(tree[std::to_string(i)].integer() == i);
        ValueTree moved(std::move(tree));
        REQUIRE(!tree && moved["A"].child_count() == 3);
        tree = std::move(moved);
        REQUIRE(!moved && tree["B"]["x"].text() == "other");
        tree.reset();
        REQUIRE(!tree && !tree.root() && !tree["A"]);
    }
    return 0;
}

#if OPENXML_ENABLE_WORD
int test_sticky_batches() {
    static_assert(!std::is_copy_constructible_v<WordBatch>);
    static_assert(std::is_move_constructible_v<WordBatch>);
    static_assert(std::same_as<decltype(std::declval<WordBatch>().finish()), Status>);
    auto env = unwrap(Env::create());
    auto doc = unwrap(env.create_word());
    REQUIRE_OK(doc.word().batch().finish());

    // A named, partially filled batch owns the facade. Successful edits are eager.
    auto edits = doc.word().batch().add_paragraph({{.text = "Kept", .bold = true}});
    REQUIRE(edits.ok());
    const auto prefix = unwrap(doc.revision());
    edits.add_watermark("bad", -1.0).add_paragraph("Skipped");
    REQUIRE(!edits.ok());
    auto first = edits.finish();
    REQUIRE(!first && first.error().is_invalid_argument());
    REQUIRE(first.error().detail.batch_step == 2);
    REQUIRE(first.error().detail.batch_method == "add_watermark");
    REQUIRE(first.error().describe().contains("step=2, method=add_watermark"));
    edits.add_paragraph("Still skipped");
    auto again = edits.finish();
    REQUIRE(!again && again.error().detail.batch_step == 2);
    REQUIRE(again.error().detail.batch_method == "add_watermark");
    REQUIRE(again.error().describe() == first.error().describe());
    REQUIRE(unwrap(doc.revision()) == prefix);

    // Return the Status to transact() to reject the entire group on failure.
    auto rejected = doc.transact([](Transaction& tx) {
        return tx.word().batch()
            .add_paragraph("Rolled back")
            .add_watermark("bad", 1.5)
            .add_paragraph("Skipped")
            .finish();
    });
    REQUIRE(!rejected && rejected.error().detail.batch_step == 2);
    REQUIRE(rejected.error().detail.batch_method == "add_watermark");
    REQUIRE(rejected.error().describe().contains("step=2, method=add_watermark"));
    REQUIRE(unwrap(doc.revision()) == prefix);
    auto view = unwrap(doc.acquire_view());
    auto text = unwrap(doc.word().inspect_text(view));
    REQUIRE(text["items"].child_count() == 1);
    REQUIRE(text["items"][0]["text"].text() == "Kept");
    return 0;
}

int test_word_batch_edits() {
    auto env = unwrap(Env::create());
    auto doc = unwrap(env.create_word());
    auto word = doc.word();
    OmmlBuilder equation;
    equation.run(OPENXML_OMML_SLOT_ROLE_BODY, "x");

    REQUIRE_OK(word.batch()
        .define_style("ReportNote", WordStyleOptions{.name = "Report Note", .size_pt = 12.0})
        .add_paragraph("Terms", "ReportNote")
        .add_paragraph("Calculation")
        .add_hyperlink("p:0", "https://example.org", "Reference")
        .add_footnote("Calculation", "Amounts in dollars")
        .insert_omml("p:1", equation)
        .add_table({{"Item", "Total"}, {"Before", "20"}})
        .update_table_cells("table:0", {{"Product"}, {"After", "42"}})
        .finish());

    // A missing bookmark is an engine error. Preserve its diagnostics even if
    // a later step would fail local validation or overwrite a table cell.
    const auto rev = unwrap(doc.revision());
    auto direct = word.replace_bookmark_text("MissingBookmark", "unused");
    REQUIRE(!direct && direct.error().is_stale());
    auto failed = word.batch()
        .replace_bookmark_text("MissingBookmark", "unused")
        .define_style("Invalid", WordStyleOptions{.size_pt = -1.0})
        .update_table_cells("table:0", {{"Skipped"}})
        .finish();
    REQUIRE(!failed && failed.error().code == direct.error().code);
    REQUIRE(failed.error().detail.op_id == direct.error().detail.op_id);
    REQUIRE(failed.error().detail.path == direct.error().detail.path);
    REQUIRE(failed.error().detail.batch_step == 1);
    REQUIRE(failed.error().detail.batch_method == "replace_bookmark_text");
    REQUIRE(failed.error().describe().contains("step=1, method=replace_bookmark_text"));
    REQUIRE(unwrap(doc.revision()) == rev);

    REQUIRE_OK(word.batch().add_toc("Contents").protect_document().finish());
    auto view = unwrap(doc.acquire_view());
    auto table = unwrap(word.inspect_table(view, "table:0"));
    const auto rows = table["rows"];
    REQUIRE(rows[0]["cells"][0]["text"].text() == "Product");
    REQUIRE(rows[0]["cells"][1]["text"].text() == "Total");
    REQUIRE(rows[1]["cells"][0]["text"].text() == "After");
    REQUIRE(rows[1]["cells"][1]["text"].text() == "42");
    auto style = unwrap(word.inspect_style(view, "style:ReportNote"));
    REQUIRE(style.as_word_style() && style.as_word_style()->font_size_pt100 == 1200);
    return 0;
}

int test_throwing_transactions() {
    auto env = throwing::Env::create();
    auto doc = env.create_word();
    const auto before = doc.revision();
    try {
        doc.transact([](auto& tx) {
            tx.word().add_paragraph("Discard on exception");
            tx.word().add_watermark("Bad input", std::numeric_limits<double>::quiet_NaN());
        });
        REQUIRE(false);
    } catch (const Exception& error) {
        REQUIRE(error.error().is_invalid_argument());
    }
    REQUIRE(doc.revision() == before);
    try {
        doc.transact([](auto& tx) -> Status {
            tx.word().add_paragraph("Discard on unexpected");
            return std::unexpected(Error::from_code(OPENXML_ERR_CANCELLED));
        });
        REQUIRE(false);
    } catch (const Exception& error) {
        REQUIRE(error.error().is_cancelled());
    }
    REQUIRE(doc.revision() == before);
    auto invalid = doc.expected().word().define_style("Bad", WordStyleOptions{.size_pt = 1e100});
    REQUIRE(!invalid && invalid.error().is_invalid_argument());
    auto rejected = doc.expected().word().format_text_range("p:0", {
        .size_pt = std::numeric_limits<double>::infinity(),
    });
    REQUIRE(!rejected && rejected.error().is_invalid_argument());
    REQUIRE_OK(doc.expected().transact([](Transaction& tx) {
        return tx.word().batch().add_paragraph("Kept {{client}}").finish();
    }));
    const auto revision = doc.revision();
    auto mismatch = doc.expected().word().fill_template({{"client", "Alice"}}, {}, {}, 0);
    REQUIRE(!mismatch && doc.revision() == revision);
    doc.word().fill_template({{"client", "Alice"}}, {}, {}, 1);
    {
        auto view = doc.acquire_view();
        auto text = doc.word().inspect_text(view);
        REQUIRE(text["items"].child_count() == 1 && text["items"][0]["text"].text() == "Kept Alice");
    }
    auto cancel = env.create_cancel_token();
    cancel.cancel();
    REQUIRE(cancel.is_cancelled());
    auto tx = doc.begin_tx();
    tx.word().add_paragraph("Preview only");
    openxml_publish_key_t key{};
    key.principal_id = to_str("fluent");
    key.session_epoch = 1;
    key.client_idempotency_key = to_str("throwing-stage");
    auto stage = tx.stage(OPENXML_STAGE_FORMAT_ZIP, key);
    auto preview = stage.preview();
    env.validate_package(preview.bytes());
    auto [published, receipt] = stage.finalize_memory();
    REQUIRE(!published.bytes().empty() && receipt.outcome == OPENXML_PUBLISH_OUTCOME_PUBLISHED);
    return 0;
}
#endif

int test_ergonomics_and_high_frequency_ops() {
#if OPENXML_ENABLE_WORD
    // A style result pins its environment even after the wrappers have gone away.
    {
        auto make_orphan_style = [] {
            auto env = throwing::Env::create();
            auto doc = env.create_word();
            doc.word().define_style("OrphanStyle", WordStyleOptions{
                .name = "Orphan Style", .based_on = "Normal", .font = "Calibri",
                .size_pt = 12.0, .color_rgba8 = rgb(0x1F4E79), .bold = true,
            });
            auto view = doc.acquire_view();
            return doc.word().inspect_style(view, "style:OrphanStyle");
        };
        auto style = make_orphan_style();
        REQUIRE(!Env::can_unload());
        REQUIRE(style.as_word_style() && style.as_word_style()->font_size_pt100 == 1200);
        style.reset();
        REQUIRE(Env::can_unload());
    }
    {
        auto env = throwing::Env::create();
        auto doc = env.create_word();
        doc.transact([](throwing::Transaction& tx) {
            auto word = tx.word();
            word.add_paragraph({
                {.text = "Hello "},
                {.text = "{{client}}", .bold = true, .color = "#1F4E79"},
                {.text = "!"},
            });
            word.format_text_occurrence("Hello", {.italic = true, .size_pt = 14.0, .color_rgba8 = rgb(0x224466)});
            word.add_hyperlink("p:0", "https://example.org", "Spec");
            word.set_header_footer({.header_text = "Header", .footer_page_number = true});
            word.configure_section({
                .page_size = "a4", .orientation = "portrait", .margin_top_pt = 54.0, .margin_bottom_pt = 54.0,
            });
            word.add_page_break();
            word.add_watermark("INTERNAL", 0.2);
            word.add_toc("Contents", 1, 3);
            word.protect_document("readOnly", true, false);
        });
        {
            auto view = doc.acquire_view();
            auto ph = doc.package().scan_placeholders(view);
            auto bookmarks = doc.word().list_bookmarks(view);
            REQUIRE(ph.root().valid() && bookmarks.root().valid());
        }
        doc.word().fill_template({{"client", "Acme Corp"}});
        doc.package().set_core_properties("Title", {}, "PrivateAuthor");
        doc.package().remove_personal_info("Anonymized");
        doc.package().remove_comments();
        REQUIRE(doc.validate().no_regressions());

        const auto tmp = std::filesystem::temp_directory_path() / "openxml_fluent_ergonomics.docx";
        doc.save(tmp);
        {
            auto reopened = env.open(tmp);
            auto view = reopened.acquire_view();
            auto text = reopened.word().inspect_text(view);
            REQUIRE(text.pool().contains("Acme Corp"));
        }
        doc.reset();
        std::error_code ec;
        std::filesystem::remove(tmp, ec);
        REQUIRE(env.all_budgets_zero());
    }
#endif

#if OPENXML_ENABLE_SHEET
    // High-frequency Sheet ops and a navigable ValueTree.
    {
        auto env = throwing::Env::create();
        auto doc = env.create_sheet("Sales");
        auto sheet = doc.sheet();
        sheet.matrix("Sales").anchor("A1").cells(2, 2, {
            CellValue::text("Region"), CellValue::text("Amount"),
            CellValue::text("North"), CellValue::number(100.0),
        }).exec();
        sheet.append_rows("Sales", {{"South", "250"}});
        sheet.set_style("Sales", "A1:B1", SheetStyleOptions{
            .font_name = "Calibri",
            .font_size = 11.0,
            .bold = true,
            .font_color = "#FFFFFF",
            .fill_color = "#1F4E79",
            .border_style = "thin",
            .border_color = "#000000",
            .align_horizontal = "center",
            .wrap_text = true,
        });
        sheet.set_dimensions("Sales", std::array<int64_t, 1>{pt_to_emu(24)},
                             std::array<int64_t, 2>{in_to_emu(1.5), in_to_emu(1.2)});
        sheet.copy_range("Sales", "A1:B3", "D1");
        sheet.set_hyperlink("Sales", "A2", "https://example.org", "North Link");
        sheet.replace_text("South", "West", "Sales");
        sheet.set_autofilter("Sales", "A1:B3");
        sheet.configure_print("Sales", "a4", "landscape", 1, 0);
        sheet.copy_sheet("Sales", "SalesCopy");
        sheet.protect_sheet("SalesCopy", "pw", true);

        auto view = doc.acquire_view();
        auto mat = sheet.read_matrix(view, "Sales", 0, 0, 3, 2);
        REQUIRE(mat["rows"][1][0].text() == "North Link");
        REQUIRE(std::fabs(mat["rows"][1][1].as_double() - 100.0) < 1e-6);
        REQUIRE(mat["rows"][2][0].text() == "West");
        REQUIRE(mat["rows"].children().size() == 3u);
        REQUIRE(doc.validate().no_regressions());
    }
#endif

#if OPENXML_ENABLE_DECK
    // High-frequency Deck ops (shapes, fill, table ops, bounds helpers).
    {
        auto env = throwing::Env::create();
        auto doc = env.create_deck();
        auto deck = doc.deck();
        deck.add_slide("blank");
        const auto revision = doc.revision();
        auto invalid = deck.expected().add_text_box("slide:0", make_bounds_in(1e100, 0, 1, 1), "bad");
        REQUIRE(!invalid && invalid.error().is_invalid_argument());
        REQUIRE(doc.revision() == revision);
        deck.add_shape("slide:0", "rect", make_bounds_pt(36, 36, 180, 72), "Card", "{{title}}");
        deck.set_shape_fill_solid("name:Card", "#0F766E");
        deck.set_shape_hyperlink("name:Card", "https://example.org", "Open");
        deck.set_shape_zorder("name:Card", OPENXML_DECK_ACTION_SET_SHAPE_ZORDER_BRING_TO_FRONT);
        deck.fill_template({{"title", "Quarterly"}});
        deck.add_table("slide:0", make_bounds_in(0.5, 2.0, 5.0, 1.5),
                       {{"K", "V"}, {"A", "1"}});
        std::string table_loc;
        {
            auto view = doc.acquire_view();
            auto slide = deck.inspect_slide(view, "slide:0");
            auto text = deck.read_text(view, "slide:0");
            REQUIRE(text["text"].text().contains("Quarterly"));
            for (const auto& sh : slide["shapes"].children()) {
                if (sh["type"].text() == "table") {
                    table_loc = std::to_string(sh["shape_id"].integer());
                    break;
                }
            }
        }
        REQUIRE(!table_loc.empty() && table_loc != "0");
        deck.update_table_cells(table_loc, {{"B", "2"}}, 1, 0);
        deck.insert_table_rows(table_loc, 2, {{"C", "3"}});
        deck.delete_table_rows(table_loc, 2, 1);
        deck.set_shape_fill_none("name:Card");
        REQUIRE(doc.validate().no_regressions());
    }
#endif
    return 0;
}

} // namespace

int main() try {
    REQUIRE(check_env_adoption());
    if (test_value_tree_child_lookup_index() != 0) return 1;
    if (test_raii_and_errors() != 0) return 1;
#if OPENXML_ENABLE_WORD
    if (test_sticky_batches() != 0 || test_word_batch_edits() != 0) return 1;
    if (test_word_tx_stage_live() != 0 || test_throwing_transactions() != 0) return 1;
#endif
#if OPENXML_ENABLE_SHEET
    if (test_matrix_receipt_dispatch() != 0) return 1;
    if (test_matrix_exec_detailed_and_env_lifetime() != 0) return 1;
    if (test_checked_dispatch() != 0 || test_throwing_matrix_failure() != 0) return 1;
    if (test_sheet_batch_edits() != 0 || test_sheet_and_stream() != 0) return 1;
#endif
#if OPENXML_ENABLE_DECK
    if (test_deck_batch_edits() != 0 || test_deck_and_stream() != 0) return 1;
#endif
    if (test_ergonomics_and_high_frequency_ops() != 0) return 1;
    // Verify as_status() and opt-in OPENXML_RETURN_IF_ERROR in both Status and Result<T> functions.
    {
        auto status_fn = [](Result<int> r) -> Status {
            OPENXML_RETURN_IF_ERROR(as_status(std::move(r)));
            return {};
        };
        auto result_fn = [](Status s) -> Result<int> {
            OPENXML_RETURN_IF_ERROR(as_status(std::move(s)));
            return 7;
        };
        REQUIRE(status_fn(42).has_value());
        auto e = Error::from_code(OPENXML_ERR_INVALID_ARGUMENT, OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS);
        e.detail.path = "Sheet1";
        e.detail.batch_step = 3;
        e.detail.batch_method = "delete_columns";
        auto sf = status_fn(std::unexpected(e));
        REQUIRE(!sf && sf.error().code == OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(sf.error().detail.path == "Sheet1");
        REQUIRE(sf.error().detail.batch_step == 3);
        REQUIRE(sf.error().detail.batch_method == "delete_columns");
        REQUIRE(result_fn({}).value() == 7);
        auto rf = result_fn(std::unexpected(e));
        REQUIRE(!rf && rf.error().detail.op_id == OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS);
        REQUIRE(rf.error().detail.path == "Sheet1");
        REQUIRE(rf.error().describe().contains("op=sheet.structure.delete_columns"));
    }
    // Verify Color, loc::*, strict ValueNodeView accessors, checked helpers, OMML ok(), op names.
    {
        const auto navy = Color::rgb(0x1F4E79);
        REQUIRE(navy.rgba8() == rgb(0x1F4E79));
        REQUIRE(navy.hex() == "#1F4E79");
        REQUIRE(Color::rgba(0x1F, 0x4E, 0x79).hex() == "#1F4E79");
        REQUIRE(loc::slide(0) == "slide:0");
        REQUIRE(loc::slide_id(256) == "slide_id:256");
        REQUIRE(loc::shape_named("Card") == "name:Card");
        REQUIRE(loc::paragraph(2) == "p:2");
        REQUIRE(loc::table(1) == "table:1");
        REQUIRE(loc::style("Note") == "style:Note");

        uint64_t bits[2]{};
        set_present<2>(bits);
        set_present<65>(bits);
        REQUIRE(bits[0] == (UINT64_C(1) << 2));
        REQUIRE(bits[1] == (UINT64_C(1) << 1));
        REQUIRE(try_to_str("ok").has_value());
        int sample_vals[2]{1, 2};
        REQUIRE(try_make_slice(sample_vals, 2).has_value());
        REQUIRE(operation_name(OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS) == "sheet.structure.delete_columns");

        NodePoolBuilder nb;
        const auto root = nb.add_object();
        (void)nb.add_integer(root, 42, "i");
        (void)nb.add_bool(root, true, "b");
        (void)nb.add_text(root, "hello", "s");
        (void)nb.add_number(root, 3.5, "n");
        REQUIRE(nb.ok());
        auto built = std::move(nb).build();
        REQUIRE(built["i"].try_integer() == 42);
        REQUIRE(built["b"].try_bool() == true);
        REQUIRE(!built["i"].try_bool().has_value());
        REQUIRE(built["s"].try_text() == std::string_view("hello"));
        REQUIRE(!built["i"].try_text().has_value());
        REQUIRE(!built["s"].try_double().has_value());
        REQUIRE(built["s"].double_or(9.0) == 9.0);
        REQUIRE(!built["s"].require_double().has_value());
        REQUIRE(built["n"].require_double().value() == 3.5);
        REQUIRE(built["missing"].double_or(-1.0) == -1.0);
        REQUIRE(!built["missing"].require_double().has_value());

        OmmlBuilder ob;
        ob.run(OPENXML_OMML_SLOT_ROLE_BODY, "z");
        REQUIRE(ob.ok() && ob.balanced());
    }
#if OPENXML_ENABLE_WORD
    {
        auto env = unwrap(Env::create());
        auto doc = unwrap(env.create_word());
        REQUIRE_OK(doc.word().batch()
            .add_paragraph("Formatted paragraph")
            .format_paragraph(loc::paragraph(0), WordParagraphFormat{
                .alignment = "center",
                .keep_next = true,
                .space_before_pt = 6.0,
                .space_after_pt = 12.0,
                .indent_left_pt = 18.0,
                .line_spacing = 1.5,
            })
            .finish());
        auto bad_pf = doc.word().format_paragraph(loc::paragraph(0), WordParagraphFormat{
            .space_before_pt = std::numeric_limits<double>::quiet_NaN(),
        });
        REQUIRE(!bad_pf && bad_pf.error().is_invalid_argument());
        auto neg_pf = doc.word().format_paragraph(loc::paragraph(0), WordParagraphFormat{.indent_left_pt = -1.0});
        REQUIRE(!neg_pf && neg_pf.error().is_invalid_argument());
        const auto tmp = std::filesystem::temp_directory_path() / "openxml_fluent_step_check.docx";
        REQUIRE_OK(doc.save(tmp));
        {
            auto reader = unwrap(WordStoryReader::open(env, tmp));
            auto s1 = unwrap(reader.read_next_step());
            REQUIRE(s1.status == WordReadStatus::Paragraph);
            REQUIRE(to_sv(s1.paragraph.text) == "Formatted paragraph");
            auto s2 = unwrap(reader.read_next_step());
            REQUIRE(s2.status == WordReadStatus::Eof);
        }
        std::error_code ec;
        std::filesystem::remove(tmp, ec);
    }

    // High-frequency Word ops: numbering, merge_documents, fill_content_control, add_chart.
    {
        auto env = unwrap(Env::create());
        auto doc = unwrap(env.create_word());
        auto other = unwrap(env.create_word());
        REQUIRE_OK(other.word().add_paragraph("Merged appendix paragraph"));
        auto other_zip = unwrap(other.save_zip());

        REQUIRE_OK(doc.word().batch()
            .add_paragraph("Item A")
            .add_paragraph("Item B")
            .set_paragraph_numbering(loc::paragraph(0), WordParagraphNumberingOptions{.num_id = 1, .ilvl = 0})
            .set_paragraph_numbering(loc::paragraph(1), WordParagraphNumberingOptions{.suppress_numbering = true})
            .merge_documents(std::as_bytes(other_zip.bytes()), true)
            .add_chart(WordChartOptions{
                .chart_type = "column",
                .title = "Quarterly Sales",
                .categories = {"Q1", "Q2"},
                .series = {WordChartSeries{.name = "Revenue", .values = {12.5, 25.0}, .color = "#1F4E79"}},
            })
            .finish());

        // Span overload of set_paragraph_numbering.
        const std::string p0 = loc::paragraph(0);
        const std::string p1 = loc::paragraph(1);
        const std::array<std::string_view, 2> para_ids{p0, p1};
        REQUIRE_OK(doc.word().set_paragraph_numbering(para_ids, WordParagraphNumberingOptions{.num_id = 1, .ilvl = 0}));

        // Add tagged content control via typed escape hatch, then test fill_content_control + strict expected_count=0.
        auto cc_req = init_request<openxml_cmd_word_add_content_control_t>();
        cc_req.tag = to_str("client_name");
        cc_req.text = to_str("Placeholder");
        set_present(cc_req.present_bits, 2);
        REQUIRE_OK(doc.word().exec(cc_req));
        auto strict_zero = doc.word().fill_content_control("client_name", "ShouldFail", {}, 0);
        REQUIRE(!strict_zero);
        REQUIRE_OK(doc.word().fill_content_control("client_name", "Acme Corp", {}, 1));

        // Invalid NaN chart value rejected before C ABI.
        auto bad_chart = doc.word().add_chart(WordChartOptions{
            .categories = {"Q1"},
            .series = {WordChartSeries{.name = "Bad", .values = {std::numeric_limits<double>::quiet_NaN()}}},
        });
        REQUIRE(!bad_chart && bad_chart.error().is_invalid_argument());

        auto view = unwrap(doc.acquire_view());
        auto text = unwrap(doc.word().inspect_text(view));
        REQUIRE(text.pool().contains("Merged appendix paragraph"));
        REQUIRE(text.pool().contains("Acme Corp"));
        auto parts = unwrap(doc.package().list_parts(view, "word/charts/"));
        REQUIRE(parts.pool().contains("word/charts/chart1.xml"));
        parts.reset();
        text.reset();
        view.reset();

        auto report = unwrap(doc.validate());
        REQUIRE(report.no_regressions());
    }
#endif
#if OPENXML_ENABLE_SHEET
    {
        auto env = unwrap(Env::create());
        auto doc = unwrap(env.create_sheet("Cells"));
        auto sheet = doc.sheet();
        REQUIRE_OK(sheet.batch("Cells")
            .set_cell("A1", CellValue::text("Label"))
            .set_cell("B1", CellValue::number(123.25))
            .finish());
        auto view = unwrap(doc.acquire_view());
        auto c0 = unwrap(sheet.read_cell(view, "Cells", "A1"));
        auto c1 = unwrap(sheet.read_cell(view, "Cells", "B1"));
        REQUIRE(c0.text == "Label");
        REQUIRE(c1.number_value == 123.25);
        auto mismatch = sheet.exec(OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS,
                                   init_request<openxml_cmd_sheet_delete_rows_t>());
        REQUIRE(!mismatch && mismatch.error().is_invalid_argument());
        REQUIRE(mismatch.error().describe().contains("op=sheet.structure.delete_columns"));
    }

    // High-frequency Sheet ops: sort, data validation, conditional format, row/col state,
    // define_name, add_chart, add_image.
    {
        auto env = unwrap(Env::create());
        auto doc = unwrap(env.create_sheet("Metrics"));
        auto sheet = doc.sheet();
        static constexpr std::array<uint8_t, 67> kPng1x1{
            0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,
            0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x08,0x06,0x00,0x00,0x00,0x1F,0x15,0xC4,
            0x89,0x00,0x00,0x00,0x0A,0x49,0x44,0x41,0x54,0x78,0x9C,0x63,0x00,0x01,0x00,0x00,
            0x05,0x00,0x01,0x0D,0x0A,0x2D,0xB4,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,
            0x42,0x60,0x82};
        REQUIRE_OK(doc.package().add_image_resource(kPng1x1, "image/png", "logo"));
        REQUIRE_OK(sheet.define_name("TaxRate", "0.08"));

        const std::array<openxml_cell_value_t, 8> data{
            CellValue::text("Region"), CellValue::text("Sales"),
            CellValue::text("East"), CellValue::number(100.0),
            CellValue::text("West"), CellValue::number(300.0),
            CellValue::text("North"), CellValue::number(200.0),
        };
        REQUIRE_OK(sheet.batch("Metrics")
            .write_matrix(0, 0, 4, 2, data)
            .sort_range("A2:B4", {SheetSortKey{.column = "B", .descending = true}})
            .add_data_validation("C2:C4", SheetDataValidationOptions{
                .kind = OPENXML_SHEET_VALIDATION_KIND_LIST,
                .items = {"Open", "Closed"},
                .show_dropdown = true,
            })
            .add_conditional_format("B2:B4", SheetConditionalFormatOptions{
                .kind = "cellIs",
                .comparison = "greaterThan",
                .formula1 = "150",
                .fill = "#C6EFCE",
                .bold = true,
            })
            .set_row_col_state("row", 2, 3, SheetRowColStateOptions{
                .outline_level = 1,
                .hidden = true,
            })
            .add_chart(SheetChartOptions{
                .chart_type = "column",
                .anchor = SheetDrawingAnchor{.from = "E2", .to = "L16"},
                .title = "Regional Sales",
                .legend = "bottom",
                .series = {SheetChartSeries{
                    .name = "Sales",
                    .categories_range = "Metrics!$A$2:$A$4",
                    .values_range = "Metrics!$B$2:$B$4",
                }},
                .data_labels = SheetChartDataLabels{.show_value = true},
                .value_axis = SheetChartAxisOptions{.title = "USD"},
            })
            .add_image("xl/media/logo.png", SheetDrawingAnchor{.from = "E18", .to = "H24"},
                       "BrandLogo", "Company Logo")
            .finish());

        // Validation guards.
        auto empty_sort = sheet.sort_range("Metrics", "A2:B4", {});
        REQUIRE(!empty_sort && empty_sort.error().is_invalid_argument());
        auto nan_chart = sheet.add_chart("Metrics", SheetChartOptions{
            .series = {SheetChartSeries{.name = "Bad", .categories = {"A"}, .values = {std::numeric_limits<double>::quiet_NaN()}}},
        });
        REQUIRE(!nan_chart && nan_chart.error().is_invalid_argument());

        auto view = unwrap(doc.acquire_view());
        REQUIRE(unwrap(sheet.read_cell(view, "Metrics", "A2")).text == "West");
        REQUIRE(unwrap(sheet.read_cell(view, "Metrics", "B2")).number_value == 300.0);
        REQUIRE(unwrap(sheet.read_cell(view, "Metrics", "A4")).text == "East");
        auto chart_parts = unwrap(doc.package().list_parts(view, "xl/charts/"));
        REQUIRE(chart_parts.pool().contains("xl/charts/chart1.xml"));
        chart_parts.reset();
        auto drawing_xml = unwrap(doc.package().read_part_xml(view, "xl/drawings/drawing1.xml"));
        REQUIRE(drawing_xml.pool().contains("BrandLogo"));
        drawing_xml.reset();
        view.reset();

        auto report = unwrap(doc.validate());
        REQUIRE(report.no_regressions());
    }
#endif
#if OPENXML_ENABLE_DECK
    // High-frequency Deck ops: import_slide, add_chart, insert/delete_table_columns, set_list_style.
    {
        auto env = unwrap(Env::create());
        auto doc = unwrap(env.create_deck());
        auto src = unwrap(env.create_deck());
        REQUIRE_OK(src.deck().add_slide("blank"));
        REQUIRE_OK(src.deck().batch("slide:0")
            .add_text_box(make_bounds_in(0.5, 0.5, 6.0, 1.0), "Imported Slide", "ImportedBox")
            .finish());
        auto src_zip = unwrap(src.save_zip());

        REQUIRE_OK(doc.deck().import_slide(std::as_bytes(src_zip.bytes()), 0));
        REQUIRE_OK(doc.deck().batch("slide:0")
            .add_text_box(make_bounds_in(0.5, 0.5, 4.0, 1.5), "First\nSecond", "Bullets")
            .add_table(make_bounds_in(0.5, 2.2, 5.0, 1.2), {{"A", "B"}, {"1", "2"}})
            .add_chart(make_bounds_in(5.8, 1.5, 3.8, 3.0), DeckChartOptions{
                .chart_type = "column",
                .title = "Deck Sales",
                .legend = "right",
                .categories = {"Q1", "Q2"},
                .series = {DeckChartSeries{.name = "S1", .values = {10.0, 20.0}, .color = "#1F4E79"}},
                .data_labels = DeckChartDataLabels{.show_value = true},
                .value_axis = DeckChartAxisOptions{.title = "Units", .min = 0.0},
            })
            .finish());
        REQUIRE_OK(doc.deck().set_list_style("name:Bullets", DeckListStyleOptions{.kind = "char", .bullet_char = "-"}));
        REQUIRE_OK(doc.deck().set_list_style("name:Bullets", DeckListStyleOptions{.kind = "number", .start_at = 1}));

        auto view = unwrap(doc.acquire_view());
        auto slide = unwrap(doc.deck().inspect_slide(view, "slide:0"));
        std::string table_id;
        for (uint32_t i = 0; i < slide["shapes"].child_count(); ++i) {
            if (slide["shapes"][i]["type"].text() == "table") {
                table_id = std::to_string(slide["shapes"][i]["shape_id"].integer());
                break;
            }
        }
        REQUIRE(!table_id.empty());
        auto parts = unwrap(doc.package().list_parts(view, "ppt/charts/"));
        REQUIRE(parts.pool().contains("ppt/charts/chart1.xml"));
        parts.reset();
        slide.reset();
        view.reset();

        const std::array<std::string_view, 2> col_vals{"C", "3"};
        REQUIRE_OK(doc.deck().batch("slide:0")
            .insert_table_columns(table_id, 2, 1, col_vals)
            .delete_table_columns(table_id, 2, 1)
            .finish());

        auto report = unwrap(doc.validate());
        REQUIRE(report.no_regressions());
    }
#endif
    std::printf("Fluent: all checks passed\n");
    return 0;
} catch (const std::exception& error) {
    std::fprintf(stderr, "Unexpected exception: %s\n", error.what());
    return 1;
}
