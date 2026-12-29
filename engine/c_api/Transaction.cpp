#include "Transaction.hpp"

using namespace ox::abi;
using ox::Budget;
using ox::WriteState;

int openxml_tx_t::abort(int reason) noexcept {
    if (!draft || !owner) return OPENXML_ERR_STALE_LOCATOR;
    auto& root = *owner;
    if (root.writer.owns(id)) {
        if (int code = status(root.writer.restore(root))) reason = code;
    }
    root.recorder.entries.truncate(recorded);
    draft.reset();
    return reason;
}
openxml_tx_t::~openxml_tx_t() {
    if (!draft) return;
    std::lock_guard lock(owner->gate);
    abort(OPENXML_OK);
}

namespace {
template<class F> int with_tx(openxml_tx_t* key, F run) noexcept {
    Pin tx(key);
    if (!tx) return OPENXML_ERR_STALE_LOCATOR;
    Pin root(tx->key);
    if (!root) return OPENXML_ERR_DOC_DETACHED;
    std::lock_guard lock(root->gate);
    if (!owns(*root, *tx)) return OPENXML_ERR_STALE_LOCATOR;
    return run(*root, *tx);
}
bool valid_string(const openxml_str_t* s) noexcept {
    return aligned(s) && !s->reserved && s->ptr && s->byte_len &&
           s->byte_len <= UINTPTR_MAX - reinterpret_cast<uintptr_t>(s->ptr);
}
}

extern "C" {
int32_t openxml_doc_state(const openxml_doc_t* key, uint32_t* state, uint64_t* revision) {
    if (!aligned(state) || !aligned(revision)) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin doc(key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    std::lock_guard lock(doc->gate);
    *state = static_cast<uint32_t>(doc->writer.state());
    *revision = doc->revision;
    return OPENXML_OK;
}
int32_t openxml_doc_restrict_writes(openxml_doc_t* key) {
    Pin doc(key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    std::lock_guard lock(doc->gate);
    if (doc->writer.state() == WriteState::Publishing ||
        doc->live_operation == openxml_doc_t::LiveOperation::Publishing) return OPENXML_ERR_TX_CONFLICT;
    doc->writer.restrict_writes();
    return OPENXML_OK;
}
int32_t openxml_doc_validate(const openxml_doc_t* key, const openxml_tx_t* tx_key,
                             openxml_validation_report_t* out, openxml_validation_issue_t* issues,
                             uint32_t capacity, const openxml_cancel_t* cancel) {
    if (!aligned(out) || (capacity && (!aligned(issues) ||
        uint64_t(capacity)*sizeof(*issues) > UINTPTR_MAX-reinterpret_cast<uintptr_t>(issues))))
        return OPENXML_ERR_INVALID_ARGUMENT;
    *out = {};
    Pin doc(key);
    Pin tx(tx_key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation token(cancel, doc->env);
    if (int e = token.check()) return e;
    std::unique_lock lock(doc->gate);
    if (!doc->writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
    ox::ValidationReport report{};
    report.context = issues;
    report.capacity = capacity;
    report.emit = [](void* buffer, unsigned i, ox::ValidationIssue issue) noexcept {
        auto array = static_cast<openxml_validation_issue_t*>(buffer);
        array[i] = {issue.path, issue.code, issue.part, issue.occurrence, unsigned(issue.introduced)};
    };
    if (!tx_key) {
        ox::ImmutableRenderSnapshot snap(doc->env);
        auto pinned = snap.pin(*doc, doc.id());
        if (pinned) {
            lock.unlock();
            if (int e = status(snap.image().validate(report, token.get()))) return e;
            *out = {report.historical, report.current, report.introduced, report.reported,
                    unsigned(report.reported < report.current)};
            return OPENXML_OK;
        }
        if (pinned.error() != ox::InternalError::ViewPinBudget &&
            pinned.error() != ox::InternalError::BudgetExceeded) {
            return status(pinned.error());
        }
        if (int e = status(doc->validate(report, token.get()))) return e;
        *out = {report.historical, report.current, report.introduced, report.reported,
                unsigned(report.reported < report.current)};
        return OPENXML_OK;
    }
    if (!tx || !owns(*doc, *tx)) return OPENXML_ERR_STALE_LOCATOR;
#if OPENXML_ENABLE_WORD
    if (auto r = doc->writer.flush_paragraphs(*tx->draft, token.get()); !r) return status(r.error());
#endif
    if (int e = status(tx->draft->validate(report, token.get()))) return e;
    *out = {report.historical, report.current, report.introduced, report.reported,
            unsigned(report.reported < report.current)};
    return OPENXML_OK;
}
int32_t openxml_tx_begin(openxml_doc_t* key, const openxml_borrow_t* expected, openxml_tx_t** out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (expected && !aligned(expected)) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin doc(key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    openxml_tx_t* handle{};
    if (int e = acquire(doc->env, Budget::private_chunks, &handle, doc->env, key)) return e;
    Pin tx(handle);
    std::lock_guard lock(doc->gate);
    const uint32_t claim = doc->live_claim.load(std::memory_order_acquire);
    if (claim == 2u) {
        revoke(handle);
        return OPENXML_ERR_DOC_DETACHED;
    }
    if (claim == 1u) {
        revoke(handle);
        return OPENXML_ERR_TX_CONFLICT;
    }
    if (!tx->owner || (expected && (expected->root != doc.id() || expected->revision != doc->revision))) {
        revoke(handle);
        return OPENXML_ERR_STALE_LOCATOR;
    }
    tx->draft.emplace(doc->env);
    tx->id = tx.id();
    auto r = doc->writer.begin(*doc, *tx->draft, tx->id);
    if (!r) { tx->draft.reset(); revoke(handle); return status(r.error()); }
    tx->recorded = doc->recorder.entries.size();
    tx->draft->log = &doc->recorder;
    *out = handle;
    return OPENXML_OK;
}
int32_t openxml_tx_write_xml(openxml_tx_t* key, const openxml_str_t* uri, const openxml_str_t* xml,
                             const openxml_cancel_t* cancel) {
    return with_tx(key, [&](openxml_doc_t& root, openxml_tx_t& tx) {
        if (root.writer.state() != WriteState::Editing) return OPENXML_ERR_TX_CONFLICT;
        if (!aligned(uri) || !aligned(xml)) return tx.abort(OPENXML_ERR_INVALID_ARGUMENT);
        if (!ptr_pad_zero(*uri) || !ptr_pad_zero(*xml)) return tx.abort(OPENXML_ERR_ABI_STRUCT_MISMATCH);
        if (!valid_string(uri) || !valid_string(xml)) return tx.abort(OPENXML_ERR_INVALID_ARGUMENT);
        Cancellation token(cancel, root.env);
        if (int e = token.check()) return tx.abort(e);
        ox::Text name{uri->ptr, uri->byte_len}, data{xml->ptr, xml->byte_len};
        if (root.recorder.enabled) {
            RecordedCommand record(root.env.memory);
            auto path = root.env.blobs.copy(name, Budget::undo);
            auto bytes = root.env.blobs.copy(data, Budget::undo);
            if (!path || !bytes) return tx.abort(OPENXML_ERR_BUDGET_EXCEEDED);
            record.uri = std::move(*path);
            record.xml = std::move(*bytes);
            record.revision = tx.draft->revision + 1;
            if (!root.recorder.entries.push(std::move(record))) return tx.abort(OPENXML_ERR_BUDGET_EXCEEDED);
        }
#if OPENXML_ENABLE_WORD
        if (auto r = root.writer.flush_paragraphs(*tx.draft, token.get()); !r) return tx.abort(status(r.error()));
#endif
        if (auto r = tx.draft->write_raw_xml(&root.writer, name, data, token.get()); !r) return tx.abort(status(r.error()));
        return OPENXML_OK;
    });
}
int32_t openxml_tx_savepoint(openxml_tx_t* key, uint64_t* id) {
    if (!aligned(id)) return OPENXML_ERR_INVALID_ARGUMENT;
    *id = 0;
    return with_tx(key, [&](openxml_doc_t& root, openxml_tx_t& tx) {
        auto mark = root.writer.savepoint(*tx.draft, root.recorder.entries.size());
        if (!mark) {
            const int error = status(mark.error());
            return mark.error() == ox::InternalError::BudgetExceeded ? tx.abort(error) : error;
        }
        *id = *mark;
        return OPENXML_OK;
    });
}
int32_t openxml_tx_rollback_to(openxml_tx_t* key, uint64_t id) {
    return with_tx(key, [&](openxml_doc_t& root, openxml_tx_t& tx) {
        auto n = root.writer.rewind(*tx.draft, id);
        if (!n) return status(n.error());
        root.recorder.entries.truncate(*n);
        return OPENXML_OK;
    });
}
int32_t openxml_tx_prepare(openxml_tx_t* key, uint64_t* candidate, const openxml_cancel_t* cancel) {
    if (!aligned(candidate)) return OPENXML_ERR_INVALID_ARGUMENT;
    *candidate = 0;
    return with_tx(key, [&](openxml_doc_t& root, openxml_tx_t& tx) {
        if (root.writer.state() != WriteState::Editing) return OPENXML_ERR_TX_CONFLICT;
        Cancellation token(cancel, root.env);
        if (int e = token.check()) return tx.abort(e);
        if (auto r = root.writer.prepare(root, *tx.draft, token.get()); !r) return tx.abort(status(r.error()));
        *candidate = tx.id;
        return OPENXML_OK;
    });
}
int32_t openxml_tx_publish(openxml_tx_t* key, uint64_t candidate) {
    return with_tx(key, [&](openxml_doc_t& root, openxml_tx_t& tx) {
        auto r = root.writer.publish(root, *tx.draft, candidate);
        if (!r) return root.writer.owns(tx.id) ? status(r.error()) : tx.abort(status(r.error()));
        finish_log(root, tx.recorded);
        tx.draft.reset();
        return OPENXML_OK;
    });
}
int32_t openxml_tx_rollback(openxml_tx_t* key) {
    return with_tx(key, [](openxml_doc_t&, openxml_tx_t& tx) { return tx.abort(OPENXML_OK); });
}
void openxml_tx_release(openxml_tx_t* key) { revoke(key); }
} // extern "C"
