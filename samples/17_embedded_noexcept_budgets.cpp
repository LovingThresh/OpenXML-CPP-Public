/// 17 - Embedded No-Exceptions / No-RTTI: explicit budgets, batch diagnostics, and clean unload.
#include <openxml/fluent.hpp>

#include <cstdio>

using namespace openxml::fluent;

#if OPENXML_FLUENT_HAS_EXCEPTIONS
#error "Build this sample with exceptions disabled"
#endif

int main() {
    // Configure explicit memory budgets so embedded hosts bound resource usage cleanly.
    EnvOptions opts;
    opts.shared_baseline(32ull * 1024 * 1024)
        .private_chunks(32ull * 1024 * 1024)
        .undo(8ull * 1024 * 1024)
        .staging(32ull * 1024 * 1024)
        .decompress(32ull * 1024 * 1024)
        .pinned_views(16ull * 1024 * 1024)
        .blob_leases(16ull * 1024 * 1024);

    auto env = Env::create(opts);
    if (!env) return 1;
    auto doc = env->create_word();
    if (!doc) return 2;
    if (!doc->word().add_paragraph("Embedded baseline")) return 3;

    // Capture a baseline borrow token to detect concurrent revisions later.
    auto base = doc->borrow();
    if (!base) return 4;

    // First error stops later steps, records step/method, and rolls back the transaction.
    auto rejected = doc->transact([](Transaction& tx) -> Status {
        return tx.word().batch()
            .add_paragraph("Discarded")
            .add_watermark("bad", 1.5)
            .add_paragraph("Skipped")
            .finish();
    }, &*base);
    if (rejected || rejected.error().detail.batch_step != 2 ||
        rejected.error().detail.batch_method != "add_watermark") {
        return 5;
    }
    auto rev_after_reject = doc->revision();
    if (!rev_after_reject || *rev_after_reject != 1) return 6;

    // Returning finish() commits the whole batch once every step succeeds.
    auto committed = doc->transact([](Transaction& tx) -> Status {
        return tx.word().batch()
            .define_style("EmbeddedNote", WordStyleOptions{.name = "Embedded Note", .size_pt = 11.0})
            .add_heading(1, "Decision")
            .add_paragraph("Committed", "EmbeddedNote")
            .finish();
    }, &*base);
    if (!committed) {
        std::fprintf(stderr, "%s\n", committed.error().describe().c_str());
        return 7;
    }

    // After commit, the earlier borrow token must be rejected as stale.
    auto stale = doc->check(*base);
    if (stale || !stale.error().is_stale()) return 8;

    // Round-trip through an in-memory ZIP buffer to verify persisted content without disk I/O.
    {
        auto bytes = doc->save_zip();
        if (!bytes) return 9;
        auto saved = env->open_zip(bytes->bytes());
        if (!saved) return 10;
        auto view = saved->acquire_view();
        if (!view) return 11;
        auto text = saved->word().inspect_text(*view);
        if (!text) return 12;
        const auto items = (*text)["items"];
        if (items.child_count() != 3 || items[0]["text"].text() != "Embedded baseline" ||
            items[1]["text"].text() != "Decision" || items[2]["text"].text() != "Committed") {
            return 13;
        }
    }

    // Drop the document and confirm every runtime budget returned to zero before unload.
    doc->reset();
    if (!env->all_budgets_zero()) return 14;
    if (!env->destroy() || !Env::can_unload()) return 15;
    std::puts("17_embedded_noexcept_budgets: ok");
    return 0;
}
