/// 05 - MVCC Views and Borrows: why readers see immutable snapshots and stale tokens are caught.
/// This prevents torn reads and lost updates when multiple components touch the same document.
#include <openxml/fluent.hpp>

#include <cstdio>
#include <expected>

using namespace openxml::fluent;

namespace {

auto run() -> Status {
    auto env = Env::create();
    if (!env) return std::unexpected(env.error());
    auto doc = env->create_word();
    if (!doc) return std::unexpected(doc.error());

    if (auto rc = as_status(doc->word().add_paragraph("Revision 1 baseline")); !rc) return rc;

    // Pin an immutable snapshot and capture a borrow token at revision 1.
    auto view_v1 = doc->acquire_view();
    if (!view_v1) return std::unexpected(view_v1.error());
    auto base = doc->borrow();
    if (!base) return std::unexpected(base.error());

    // Advance the document to revision 2 while view_v1 is still alive.
    auto tx_ok = doc->transact([](Transaction& tx) -> Status {
        return tx.word().batch()
            .add_paragraph("Revision 2 update")
            .finish();
    });
    if (!tx_ok) return tx_ok;

    // view_v1 must still observe the exact 1-paragraph snapshot from when it was acquired.
    auto text_v1 = doc->word().inspect_text(*view_v1);
    if (!text_v1) return std::unexpected(text_v1.error());
    if ((*text_v1)["items"].child_count() != 1) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    // Acquire a fresh view at revision 2 and inspect which parts changed since `base`.
    auto view_v2 = doc->acquire_view();
    if (!view_v2) return std::unexpected(view_v2.error());
    auto text_v2 = doc->word().inspect_text(*view_v2);
    if (!text_v2) return std::unexpected(text_v2.error());
    if ((*text_v2)["items"].child_count() != 2) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    auto diff = view_v2->changes_since(*base);
    if (!diff) return std::unexpected(diff.error());
    if (diff->summary.reported == 0) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    // The earlier borrow token is now stale, so optimistic writers refuse to overwrite blindly.
    auto check = doc->check(*base);
    if (check || !check.error().is_stale()) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }
    return {};
}

} // namespace

int main() {
    if (auto status = run(); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("05_mvcc_views_and_borrows: ok");
    return 0;
}
