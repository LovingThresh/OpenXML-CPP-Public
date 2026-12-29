/// 04 - Transactions and Rollback: why real Office editing needs atomic commits and savepoints.
/// Standalone batch() keeps earlier successes; transact() + finish() rolls back the entire group.
#include <openxml/fluent.hpp>

#include <cstdio>
#include <expected>

using namespace openxml::fluent;

namespace {

auto paragraph_count(Document& doc) -> Result<std::size_t> {
    auto view = doc.acquire_view();
    if (!view) return std::unexpected(view.error());
    auto text = doc.word().inspect_text(*view);
    if (!text) return std::unexpected(text.error());
    return (*text)["items"].child_count();
}

auto run() -> Status {
    auto env = Env::create();
    if (!env) return std::unexpected(env.error());
    auto doc = env->create_word();
    if (!doc) return std::unexpected(doc.error());

    // 1. Standalone batch(): step 1 succeeds and stays committed; step 2 fails and skips step 3.
    auto partial = doc->word().batch()
        .add_paragraph("Kept from standalone batch")
        .add_watermark("bad", 1.5)
        .add_paragraph("Skipped after first error")
        .finish();
    if (partial || partial.error().detail.batch_step != 2 ||
        partial.error().detail.batch_method != "add_watermark") {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }
    auto rev_after_partial = doc->revision();
    if (!rev_after_partial) return std::unexpected(rev_after_partial.error());

    // 2. Atomic transact(): returning the failed batch Status rolls back step 1 as well.
    auto rolled_back = doc->transact([](Transaction& tx) -> Status {
        return tx.word().batch()
            .add_paragraph("Must not persist")
            .add_watermark("bad", -0.5)
            .add_paragraph("Skipped")
            .finish();
    });
    if (rolled_back || rolled_back.error().detail.batch_step != 2) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }
    auto rev_after_tx = doc->revision();
    if (!rev_after_tx || *rev_after_tx != *rev_after_partial) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    // 3. Uncommitted Transaction rolls back automatically on scope exit (RAII safety).
    {
        auto tx = doc->begin_tx();
        if (!tx) return std::unexpected(tx.error());
        if (auto rc = as_status(tx->word().add_paragraph("Uncommitted draft")); !rc) return rc;
    }

    // 4. Nested savepoint(): discard a tentative clause without aborting the outer transaction.
    auto committed = doc->transact([](Transaction& tx) -> Status {
        auto word = tx.word().batch();
        word.add_paragraph("Approved clause");
        if (!word.ok()) return word.finish();

        auto sp = tx.savepoint();
        if (!sp) return std::unexpected(sp.error());
        word.add_paragraph("Discarded by savepoint");
        if (!word.ok()) return word.finish();
        if (auto rb = tx.rollback_to(*sp); !rb) return rb;

        return word.add_paragraph("Final signature line").finish();
    });
    if (!committed) return committed;

    auto count = paragraph_count(*doc);
    if (!count) return std::unexpected(count.error());
    if (*count != 3) return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    return {};
}

} // namespace

int main() {
    if (auto status = run(); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("04_transactions_and_rollback: ok");
    return 0;
}
