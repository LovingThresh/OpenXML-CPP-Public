#include "Transaction.hpp"

using namespace ox::abi;
using ox::Budget;
using ox::Text;
using ox::WriteState;

struct openxml_stage_t {
    ox::Environment& env;
    Pin<openxml_tx_t> tx;
    ox::Blob bytes;
    Publication request;
    bool active{};
    openxml_stage_t(ox::Environment& e, openxml_tx_t* owner) noexcept : env(e), tx(owner) {}
    ~openxml_stage_t() {
        if (!active) return;
        std::lock_guard lock(tx->owner->gate);
        tx->abort(OPENXML_OK);
    }
};

namespace {
constexpr auto published = OPENXML_PUBLISH_OUTCOME_PUBLISHED;
constexpr auto uncertain = OPENXML_PUBLISH_OUTCOME_UNCERTAIN;
constexpr auto conflict = OPENXML_ERR_TX_CONFLICT;
constexpr auto invalid = OPENXML_ERR_INVALID_ARGUMENT;

auto serialize(ox::Document& doc, uint32_t format, ox::Cancel cancel) noexcept -> ox::Expected<ox::Blob> {
    if (format == OPENXML_STAGE_FORMAT_ZIP) return doc.save_zip(cancel);
    if (format == OPENXML_STAGE_FORMAT_FLAT) return doc.save_flat(cancel);
    if (doc.packaged()) return std::unexpected(ox::InternalError::InvalidArgument);
    uint64_t size{};
    if (auto r = doc.snapshot(nullptr, 0, size); !r) return std::unexpected(r.error());
    if (size > SIZE_MAX) return std::unexpected(ox::InternalError::BudgetExceeded);
    return doc.env.blobs.assemble(static_cast<std::size_t>(size), [&](std::byte* dest) {
        return doc.snapshot(reinterpret_cast<char*>(dest), static_cast<std::size_t>(size), size);
    });
}

int copy_text(openxml_str_t src, uint32_t limit, ox::Environment& env, ox::Blob& dst) noexcept {
    if (!src.byte_len || src.byte_len > limit) return invalid;
    if (auto e = validate_text(src)) return e;
    auto copy = env.blobs.copy({src.ptr, src.byte_len}, Budget::undo);
    if (!copy) return status(copy.error());
    dst = std::move(*copy);
    return OPENXML_OK;
}

bool same_request(const Publication& a, const Publication& b) noexcept {
    return a.digest == b.digest && a.format == b.format && a.destination == b.destination &&
           a.path.text() == b.path.text() && a.expected.text() == b.expected.text();
}

// The document owns the key space, so a new instance never inherits a
// previous receipt. Reserve the record before the first external effect.
template<class Deliver>
int finalize(openxml_stage_t& stage, Destination sink, openxml_publish_receipt_t& result,
             Deliver deliver, ox::Blob path = {}, ox::Blob expected = {}) noexcept {
    auto& tx = *stage.tx;
    Pin doc(tx.key);
    if (!doc) return OPENXML_ERR_DOC_DETACHED;
    std::unique_lock lock(doc->gate);
    if (!stage.active || doc->writer.state() != WriteState::Pending || !doc->writer.owns(tx.id)) return conflict;
    auto& root = *doc;
    auto& records = root.publications;
    auto& request = stage.request;
    result.revision = root.revision;
    request.destination = sink;
    request.path = std::move(path);
    request.expected = std::move(expected);
    stage.active = false;
    auto count = records.size();
    if (request.client) {
        for (std::size_t i = 0; i < count; ++i) {
            auto& prev = records[i];
            if (prev.epoch != request.epoch || prev.principal.text() != request.principal.text() ||
                prev.client.text() != request.client.text()) continue;
            if (!same_request(request, prev)) return tx.abort(conflict);
            result = prev.receipt;
            result.replayed = 1;
            return tx.abort(result.outcome == published ? OPENXML_OK : OPENXML_ERR_PUBLISH_UNCERTAIN);
        }
        if (count >= 1024) return tx.abort(OPENXML_ERR_BUDGET_EXCEEDED);
        if (auto r = records.push(request); !r) return tx.abort(status(r.error()));
    }
    if (auto r = root.writer.start_publish(root, *tx.draft, tx.id); !r) {
        records.truncate(count);
        return tx.abort(status(r.error()));
    }
    // The publishing state excludes other writers while readers still see
    // the previous root. In particular, a sink may call back into doc_state.
    lock.unlock();
    const int code = deliver(result);
    lock.lock();
    if (result.outcome == published) {
        root.writer.finish_publish(root, *tx.draft);
        finish_log(root, tx.recorded);
        tx.draft.reset();
        result.revision = root.revision;
    } else {
        if (result.outcome != uncertain) records.truncate(count);
        if (int e = tx.abort(OPENXML_OK)) return e;
    }
    if (records.size() > count) records[count].receipt = result;
    return code;
}
} // namespace

extern "C" {
int32_t openxml_tx_stage(openxml_tx_t* handle, uint32_t format, const openxml_publish_key_t* key,
                         uint32_t dry_run, const openxml_cancel_t* cancel, openxml_stage_t** out) {
    if (!aligned(out)) return invalid;
    *out = nullptr;
    if (format > OPENXML_STAGE_FORMAT_SNAPSHOT || dry_run > 1 || (key && !aligned(key))) return invalid;
    Pin tx(handle);
    if (!tx) return OPENXML_ERR_STALE_LOCATOR;
    Pin doc(tx->key);
    if (!doc) return OPENXML_ERR_DOC_DETACHED;
    std::unique_lock lock(doc->gate);
    if (!owns(*doc, *tx) || doc->writer.state() != WriteState::Editing) return conflict;
    Cancellation token(cancel, doc->env);
    if (int e = token.check()) return tx->abort(e);

    ox::Blob principal{};
    ox::Blob client{};
    uint64_t epoch{};
    if (key) {
        if (int e = copy_text(key->principal_id, 255, doc->env, principal)) return tx->abort(e);
        if (int e = copy_text(key->client_idempotency_key, 255, doc->env, client)) return tx->abort(e);
        epoch = key->session_epoch;
    }
    if (auto check = doc->writer.prepare(*doc, *tx->draft, token.get()); !check) {
        return tx->abort(status(check.error()));
    }

    // Freeze draft while releasing doc->gate so serialization and hashing do not block readers.
    tx->staging = true;
    lock.unlock();
    auto data = serialize(*tx->draft, format, token.get());
    ox::Sha256Hex digest{};
    if (data) digest = ox::sha256(data->bytes());
    const int tok_rc = token.check();
    lock.lock();
    tx->staging = false;

    if (!owns(*doc, *tx) || doc->writer.state() != WriteState::Pending) return conflict;
    if (!data) return tx->abort(status(data.error()));
    if (tok_rc) return tx->abort(tok_rc);

    auto init = [&](openxml_stage_t& stage) -> int {
        if (!stage.tx) return OPENXML_ERR_STALE_LOCATOR;
        auto& r = stage.request;
        r.format = format;
        r.principal = std::move(principal);
        r.client = std::move(client);
        r.epoch = epoch;
        stage.bytes = std::move(*data);
        r.digest = digest;
        return OPENXML_OK;
    };
    if (int e = acquire_initialized(doc->env, Budget::staging, out, init, doc->env, handle)) return tx->abort(e);
    Pin stage(*out);
    if (dry_run) return tx->abort(OPENXML_OK);
    tx->staged = stage->active = true;
    return OPENXML_OK;
}

int32_t openxml_stage_preview(const openxml_stage_t* handle, openxml_blob_lease_t** out) {
    if (!aligned(out)) return invalid;
    *out = nullptr;
    Pin stage(handle);
    if (!stage) return OPENXML_ERR_STALE_LOCATOR;
    return lease(stage->env, stage->bytes, out);
}

int32_t openxml_stage_sha256(const openxml_stage_t* handle, char* hex, uint32_t capacity) {
    if (!hex || capacity < 65) return invalid;
    Pin stage(handle);
    if (!stage) return OPENXML_ERR_STALE_LOCATOR;
    std::memcpy(hex, stage->request.digest.data(), 64);
    hex[64] = '\0';
    return OPENXML_OK;
}

int32_t openxml_stage_finalize_memory(openxml_stage_t* handle, openxml_blob_lease_t** out,
                                      openxml_publish_receipt_t* receipt) {
    if (!aligned(out) || !aligned(receipt)) return invalid;
    *out = nullptr;
    *receipt = {};
    Pin stage(handle);
    if (!stage) return OPENXML_ERR_STALE_LOCATOR;
    openxml_blob_lease_t* data{};
    if (int e = lease(stage->env, stage->bytes, &data)) return e;
    int code = finalize(*stage, Destination::Memory, *receipt, [&](auto& r) {
        r.outcome = published;
        r.written = stage->bytes.bytes().size();
        return OPENXML_OK;
    });
    if (code) revoke(data);
    else *out = data;
    return code;
}

int32_t openxml_stage_finalize_file(openxml_stage_t* handle, const openxml_str_t* path,
                                    const openxml_str_t* expected, openxml_publish_receipt_t* receipt) {
    if (!aligned(receipt)) return invalid;
    *receipt = {};
    if (!aligned(path) || (expected && !aligned(expected))) return invalid;
    Pin stage(handle);
    if (!stage) return OPENXML_ERR_STALE_LOCATOR;
    ox::Blob file, prior;
    if (int e = copy_text(*path, 32767*4, stage->env, file)) return e;
    if (expected) {
        if (int e = copy_text(*expected, 64, stage->env, prior)) return e;
        if (prior.text().size() != 64 || prior.text().find_first_not_of("0123456789abcdef") != Text::npos)
            return invalid;
    }
    return finalize(*stage, Destination::File, *receipt, [&](auto& r) {
        using enum ox::FileOutcome;
        const auto& request = stage->request;
        switch (ox::publish_file(request.path.text(), request.expected.text(), stage->bytes.bytes(), request.digest)) {
        case Published:
            r.outcome = published;
            r.written = stage->bytes.bytes().size();
            return OPENXML_OK;
        case Conflict: return conflict;
        case Unsupported: return OPENXML_ERR_FEATURE_DISABLED;
        case Uncertain: r.outcome = uncertain; return OPENXML_ERR_PUBLISH_UNCERTAIN;
        default: return OPENXML_ERR_PUBLISH_IO;
        }
    }, std::move(file), std::move(prior));
}

int32_t openxml_stage_finalize_stream(openxml_stage_t* handle, void* context, openxml_stream_write_fn write,
                                      openxml_stream_commit_fn commit, openxml_stream_abort_fn abort,
                                      openxml_publish_receipt_t* receipt) {
    if (!aligned(receipt)) return invalid;
    *receipt = {};
    if (!write || bool(commit) != bool(abort)) return invalid;
    Pin stage(handle);
    if (!stage) return OPENXML_ERR_STALE_LOCATOR;
    return finalize(*stage, Destination::Stream, *receipt, [&](auto& r) {
        auto bytes = stage->bytes.bytes();
        r.written = write(context, bytes.data(), bytes.size());
        if (r.written != bytes.size()) {
            if (abort) abort(context);
            else if (r.written) r.outcome = uncertain;
            return r.outcome == uncertain ? OPENXML_ERR_PUBLISH_UNCERTAIN : OPENXML_ERR_PUBLISH_IO;
        }
        const auto outcome = commit ? commit(context) : uint32_t(published);
        if (outcome == OPENXML_PUBLISH_OUTCOME_NOT_PUBLISHED) {
            abort(context);
            return OPENXML_ERR_PUBLISH_IO;
        }
        r.outcome = outcome == published ? published : uncertain;
        return r.outcome == published ? OPENXML_OK : OPENXML_ERR_PUBLISH_UNCERTAIN;
    });
}
void openxml_stage_release(openxml_stage_t* handle) { revoke(handle); }
} // extern "C"
