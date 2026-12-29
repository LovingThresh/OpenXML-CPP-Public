#include "Handles.hpp"

namespace ox::abi {
int status(InternalError e) noexcept {
    using enum InternalError;
    switch (e) {
    case BudgetExceeded: return OPENXML_ERR_BUDGET_EXCEEDED;
    case ViewPinBudget: return OPENXML_ERR_VIEW_PIN_BUDGET;
    case InvalidXml: return OPENXML_ERR_INVALID_UTF8_OR_XML;
    case MalformedArchive: return OPENXML_ERR_MALFORMED_ARCHIVE;
    case SecurityLimit: return OPENXML_ERR_SECURITY_LIMIT;
    case Encrypted: return OPENXML_ERR_ENCRYPTED_PACKAGE;
    case Cancelled: return OPENXML_ERR_CANCELLED;
    case Stale: return OPENXML_ERR_STALE_LOCATOR;
    case Busy: return OPENXML_ERR_ENV_BUSY;
    case Validation: return OPENXML_ERR_VALIDATION;
    case ReadOnly: return OPENXML_ERR_READ_ONLY;
    case Unsupported: return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    case Conflict: return OPENXML_ERR_TX_CONFLICT;
    case Quarantined: return OPENXML_ERR_DOC_QUARANTINED;
    default: return OPENXML_ERR_INVALID_ARGUMENT;
    }
}
struct Fault { unsigned category; uint8_t retryable; };
static Fault classify(int code) noexcept {
    switch (code) {
#include "generated/errors.inc"
    default: return {OPENXML_ERROR_CATEGORY_INPUT_REJECT, 0};
    }
}

int report(Environment& env, int code, unsigned op, unsigned phase, Text path, openxml_error_t** out) noexcept {
    // Paths are static schema names, never borrowed request strings. Preserve
    // the primary error if even the independent diagnostic budget is exhausted.
    if (out && code) acquire(env, Budget::blob_leases, out, env, code, op, phase, path);
    return code;
}
} // namespace ox::abi

using namespace ox::abi;

openxml_error_t::openxml_error_t(ox::Environment& e, int code, unsigned op, unsigned phase, ox::Text path) noexcept
    : env(e) {
    auto fault = classify(code);
    detail.path.ptr = path.data();
    detail.path.byte_len = static_cast<uint32_t>(path.size());
    detail.code = code;
    detail.op_id = op;
    detail.category = fault.category;
    detail.phase = static_cast<uint8_t>(phase);
    detail.retryable = fault.retryable;
}

extern "C" {
int32_t openxml_can_unload(void) { return registry.environments.load() == 0; }
int32_t openxml_env_destroy(openxml_env_t* env) {
    return env ? revoke(env) : OPENXML_ERR_INVALID_ARGUMENT;
}
int32_t openxml_env_budget(const openxml_env_t* key, uint32_t index, uint64_t* used, uint64_t* limit) {
    if (!aligned(used) || !aligned(limit) || index >= ox::budget_count) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin env(key);
    if (!env) return OPENXML_ERR_STALE_LOCATOR;
    *used = env->memory.used(ox::Budget(index));
    *limit = env->memory.limit(ox::Budget(index));
    return OPENXML_OK;
}
int32_t openxml_env_record(openxml_env_t* key, uint32_t enabled) {
    if (enabled > 1) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin env(key);
    if (!env) return OPENXML_ERR_STALE_LOCATOR;
    env->recording = enabled != 0;
    return OPENXML_OK;
}
int32_t openxml_doc_create(openxml_env_t* key, openxml_doc_t** out) {
    if (!key || !aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    Pin env(key);
    if (!env) return OPENXML_ERR_STALE_LOCATOR;
    return acquire(*env, ox::Budget::shared_baseline, out, *env);
}
void openxml_doc_release(openxml_doc_t* doc) { revoke(doc); }
int32_t openxml_doc_borrow(const openxml_doc_t* key, openxml_borrow_t* out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin doc(key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    std::lock_guard lock(doc->gate);
    if (!doc->writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
    *out = {doc.id(), doc->revision};
    return OPENXML_OK;
}
int32_t openxml_doc_check(const openxml_doc_t* key, const openxml_borrow_t* ref) {
    if (!aligned(ref)) return OPENXML_ERR_INVALID_ARGUMENT;
    openxml_borrow_t current{};
    if (int e = openxml_doc_borrow(key, &current)) return e;
    return current.root == ref->root && current.revision == ref->revision ? OPENXML_OK : OPENXML_ERR_STALE_LOCATOR;
}
int32_t openxml_cancel_create(openxml_env_t* key, openxml_cancel_t** out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    Pin env(key);
    if (!env) return OPENXML_ERR_STALE_LOCATOR;
    return acquire(*env, ox::Budget::shared_baseline, out, *env);
}
int32_t openxml_cancel_request(openxml_cancel_t* key) {
    Pin token(key);
    if (!token) return OPENXML_ERR_STALE_LOCATOR;
    token->requested.store(true, std::memory_order_relaxed);
    return OPENXML_OK;
}
int32_t openxml_cancel_poll(const openxml_cancel_t* key) {
    Pin token(key);
    if (!token) return OPENXML_ERR_STALE_LOCATOR;
    return token->requested.load(std::memory_order_relaxed) ? OPENXML_ERR_CANCELLED : OPENXML_OK;
}
void openxml_cancel_release(openxml_cancel_t* key) { revoke(key); }
int32_t openxml_error_detail(const openxml_error_t* key, openxml_error_detail_t* out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin error(key);
    if (!error) return OPENXML_ERR_STALE_LOCATOR;
    *out = error->detail;
    return OPENXML_OK;
}
void openxml_error_release(openxml_error_t* error) { revoke(error); }
int32_t openxml_word_writer_create(openxml_env_t* key, const openxml_word_writer_options_t* options,
                                   openxml_word_writer_t** out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    Pin env(key);
    if (!env) return OPENXML_ERR_STALE_LOCATOR;
    if (options) {
        openxml_word_writer_options_t copy{};
        if (int e = copy_input_prefix(options, copy)) return e;
        if (copy.flags_reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    }
    return OPENXML_ERR_FEATURE_DISABLED;
}
void openxml_word_writer_release(openxml_word_writer_t* writer) { (void)writer; }
int32_t openxml_durable_uid_validate(const openxml_durable_uid_t* uid) {
    if (!aligned(uid)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (uid->reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    switch (uid->scheme) {
    case OPENXML_DURABLE_UID_SCHEME_NONE:
        return (uid->lo == 0 && uid->hi == 0) ? OPENXML_OK : OPENXML_ERR_INVALID_ARGUMENT;
    case OPENXML_DURABLE_UID_SCHEME_WORD_PARA_ID_HEX8:
        return (uid->hi == 0 && uid->lo > 0 && uid->lo < 0x80000000u) ? OPENXML_OK : OPENXML_ERR_INVALID_ARGUMENT;
    case OPENXML_DURABLE_UID_SCHEME_UUID_V4_BINARY:
    case OPENXML_DURABLE_UID_SCHEME_HASH_BLAKE3_128:
        return (uid->lo != 0 || uid->hi != 0) ? OPENXML_OK : OPENXML_ERR_INVALID_ARGUMENT;
    default:
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
}
} // extern "C"
