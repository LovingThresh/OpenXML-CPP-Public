#include "Handles.hpp"

using namespace ox::abi;

namespace ox::abi {
int lease(ox::Environment& env, ox::Expected<ox::Blob> blob, openxml_blob_lease_t** out) noexcept {
    if (!blob) return status(blob.error());
    auto bytes = blob->bytes().size();
    if (bytes) {
        auto charge = env.memory.charge(ox::Budget::blob_leases, bytes);
        if (!charge) return status(charge.error());
    }
    if (int e = acquire(env, ox::Budget::blob_leases, out, env, std::move(*blob))) {
        env.memory.refund(ox::Budget::blob_leases, bytes);
        return e;
    }
    Pin pinned(*out);
    pinned->debit = bytes;
    return OPENXML_OK;
}
}

extern "C" {
static int open_package(openxml_env_t* key, const void* data, uint64_t size, bool flat, bool selection,
                             const openxml_cancel_t* cancel, openxml_doc_t** out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (!data || !size || size > UINTPTR_MAX - reinterpret_cast<uintptr_t>(data)) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin env(key);
    if (!env) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation token(cancel, *env);
    if (int e = token.check()) return e;
    openxml_doc_t* handle{};
    if (int e = acquire(*env, ox::Budget::shared_baseline, &handle, *env)) return e;
    Pin doc(handle);
    auto result = doc->open_package({static_cast<const std::byte*>(data), static_cast<size_t>(size)}, flat, selection, token.get());
    if (!result) { revoke(handle); return status(result.error()); }
    if (doc->recorder.enabled) {
        auto source = env->blobs.intern({static_cast<const std::byte*>(data), static_cast<size_t>(size)}, ox::Budget::undo);
        if (!source) { revoke(handle); return status(source.error()); }
        doc->source = std::move(*source);
        doc->source_flat = flat;
    }
    *out = handle;
    return OPENXML_OK;
}

static int parse_open_options(const openxml_open_options_t* options, bool flat, bool& selection) noexcept {
    selection = false;
    if (!options) return OPENXML_OK;
    openxml_open_options_t copy{};
    if (int e = copy_input_prefix(options, copy)) return e;
    if (copy.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
#if UINTPTR_MAX == 0xFFFFFFFFu
    if ((copy.present_bits[0] & (UINT64_C(1) << 1)) && copy._ptr_pad_password_provider)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((copy.present_bits[0] & (UINT64_C(1) << 2)) && copy._ptr_pad_password_context)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
#endif
    if (copy.present_bits[0] & (UINT64_C(1) << 0)) {
        if (copy.session > OPENXML_SESSION_FRAGMENT) return OPENXML_ERR_INVALID_ARGUMENT;
        if (!flat && copy.session != OPENXML_SESSION_PACKAGE) return OPENXML_ERR_INVALID_ARGUMENT;
        selection = copy.session == OPENXML_SESSION_FRAGMENT;
    }
    if (copy.present_bits[0] & ((UINT64_C(1) << 1) | (UINT64_C(1) << 2)))
        return OPENXML_ERR_FEATURE_DISABLED;
    return OPENXML_OK;
}

int32_t openxml_doc_open_zip(openxml_env_t* key, const void* data, uint64_t size,
                             const openxml_cancel_t* cancel, openxml_doc_t** out) {
    return open_package(key, data, size, false, false, cancel, out);
}
int32_t openxml_doc_open_zip_ex(openxml_env_t* key, const void* data, uint64_t size,
                                const openxml_open_options_t* options,
                                const openxml_cancel_t* cancel, openxml_doc_t** out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    bool selection = false;
    if (int e = parse_open_options(options, false, selection)) return e;
    return open_package(key, data, size, false, selection, cancel, out);
}
int32_t openxml_doc_open_flat(openxml_env_t* key, const void* data, uint64_t size, uint32_t session,
                              const openxml_cancel_t* cancel, openxml_doc_t** out) {
    if (session > OPENXML_SESSION_FRAGMENT) {
        if (aligned(out)) *out = nullptr;
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return open_package(key, data, size, true, session == OPENXML_SESSION_FRAGMENT, cancel, out);
}
int32_t openxml_doc_open_flat_ex(openxml_env_t* key, const void* data, uint64_t size,
                                 const openxml_open_options_t* options,
                                 const openxml_cancel_t* cancel, openxml_doc_t** out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    bool selection = false;
    if (int e = parse_open_options(options, true, selection)) return e;
    return open_package(key, data, size, true, selection, cancel, out);
}
int32_t openxml_doc_session(const openxml_doc_t* key, uint32_t* session) {
    if (!aligned(session)) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin doc(key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    *session = doc->fragment ? OPENXML_SESSION_FRAGMENT : OPENXML_SESSION_PACKAGE;
    return OPENXML_OK;
}
int32_t openxml_doc_info(const openxml_doc_t* key, openxml_doc_info_t* out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    constexpr size_t min_size = offsetof(openxml_doc_info_t, present_bits) + sizeof(out->present_bits);
    const uint32_t caller_size = out->hdr.struct_size;
    if (caller_size < min_size || out->hdr.flags || out->hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (has_unknown_bits(out->present_bits, UINT64_C(63))) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (caller_size >= offsetof(openxml_doc_info_t, reserved_flags) + sizeof(out->reserved_flags) &&
        out->reserved_flags)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (caller_size >= offsetof(openxml_doc_info_t, reserved) + sizeof(out->reserved) && out->reserved)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    Pin doc(key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    std::lock_guard lock(doc->gate);
    if (!doc->writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
    openxml_doc_info_t full{};
    full.hdr.struct_size = std::min<uint32_t>(caller_size, static_cast<uint32_t>(sizeof(full)));
    full.hdr.abi_minor = OPENXML_ABI_MINOR;
    if (caller_size >= offsetof(openxml_doc_info_t, revision) + sizeof(full.revision)) {
        full.revision = doc->revision;
        full.present_bits[0] |= UINT64_C(1) << 0;
    }
    if (caller_size >= offsetof(openxml_doc_info_t, part_count) + sizeof(full.part_count)) {
        full.part_count = doc->part_count();
        full.present_bits[0] |= UINT64_C(1) << 1;
    }
    if (caller_size >= offsetof(openxml_doc_info_t, session) + sizeof(full.session)) {
        full.session = doc->fragment ? OPENXML_SESSION_FRAGMENT : OPENXML_SESSION_PACKAGE;
        full.present_bits[0] |= UINT64_C(1) << 2;
    }
    if (caller_size >= offsetof(openxml_doc_info_t, has_digital_signatures) + sizeof(full.has_digital_signatures)) {
        full.has_digital_signatures = doc->has_digital_signatures() ? 1u : 0u;
        full.present_bits[0] |= UINT64_C(1) << 3;
    }
    if (caller_size >= offsetof(openxml_doc_info_t, encrypted) + sizeof(full.encrypted)) {
        full.encrypted = 0;
        full.present_bits[0] |= UINT64_C(1) << 4;
    }
    if (caller_size >= offsetof(openxml_doc_info_t, document_uid) + sizeof(full.document_uid)) {
        full.document_uid = {0, 0, OPENXML_DURABLE_UID_SCHEME_NONE, 0};
        full.present_bits[0] |= UINT64_C(1) << 5;
    }
    write_extensible_output(out, caller_size, full);
    return OPENXML_OK;
}

int32_t openxml_doc_part(const openxml_doc_t* key, const openxml_str_t* uri, openxml_blob_lease_t** out,
                         const openxml_cancel_t* cancel) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (!aligned(uri)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!ptr_pad_zero(*uri) || uri->reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!uri->ptr || !uri->byte_len ||
        uri->byte_len > UINTPTR_MAX - reinterpret_cast<uintptr_t>(uri->ptr)) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin doc(key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation token(cancel, doc->env);
    if (int e = token.check()) return e;
    std::lock_guard lock(doc->gate);
    if (!doc->writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
    return lease(doc->env, doc->part({uri->ptr, uri->byte_len}, token.get()), out);
}
int32_t openxml_view_part(const openxml_view_t* key, const openxml_str_t* uri, openxml_blob_lease_t** out,
                          const openxml_cancel_t* cancel) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (!aligned(uri)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!ptr_pad_zero(*uri) || uri->reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!uri->ptr || !uri->byte_len ||
        uri->byte_len > UINTPTR_MAX - reinterpret_cast<uintptr_t>(uri->ptr)) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation token(cancel, view->env);
    if (int e = token.check()) return e;
    return lease(view->env, view->snapshot.image().part({uri->ptr, uri->byte_len}, token.get()), out);
}
static int save_package(bool flat, const openxml_doc_t* key, openxml_blob_lease_t** out, const openxml_cancel_t* cancel) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    Pin doc(key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    Cancellation token(cancel, doc->env);
    if (int e = token.check()) return e;
    std::unique_lock lock(doc->gate);
    if (!doc->writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
    ox::ImmutableRenderSnapshot snap(doc->env);
    auto pinned = snap.pin(*doc, doc.id());
    if (pinned) {
        lock.unlock();
        return lease(doc->env, flat ? snap.image().save_flat(token.get()) : snap.image().save_zip(token.get()), out);
    }
    if (pinned.error() != ox::InternalError::ViewPinBudget &&
        pinned.error() != ox::InternalError::BudgetExceeded) {
        return status(pinned.error());
    }
    return lease(doc->env, flat ? doc->save_flat(token.get()) : doc->save_zip(token.get()), out);
}
int32_t openxml_doc_save_zip(const openxml_doc_t* doc, openxml_blob_lease_t** out, const openxml_cancel_t* cancel) {
    return save_package(false, doc, out, cancel);
}
int32_t openxml_doc_save_flat(const openxml_doc_t* doc, openxml_blob_lease_t** out, const openxml_cancel_t* cancel) {
    return save_package(true, doc, out, cancel);
}
int32_t openxml_blob_data(const openxml_blob_lease_t* key, const void** data, uint64_t* size) {
    if (!aligned(data) || !aligned(size)) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin lease(key);
    if (!lease) return OPENXML_ERR_STALE_LOCATOR;
    auto bytes = lease->blob.bytes();
    *data = bytes.data();
    *size = bytes.size();
    return OPENXML_OK;
}
void openxml_blob_release(openxml_blob_lease_t* key) { revoke(key); }
} // extern "C"
