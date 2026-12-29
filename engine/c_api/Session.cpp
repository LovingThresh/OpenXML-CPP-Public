#include "Handles.hpp"
#include <openxml/c/openxml_session.h>
#include <cstring>
#include <mutex>

using namespace ox::abi;

struct openxml_session_t {
    ox::Environment& env;
    mutable std::mutex gate;
    NodePin<openxml_doc_t> owned_doc;
    openxml_doc_t* weak_doc{};
    uint64_t doc_root_id{};
    uint32_t attach_mode{};
    uint32_t host_kind{};
    uint32_t session_perms{OPENXML_SESSION_PERM_ALL};
    uint32_t host_perms{OPENXML_SESSION_PERM_ALL};
    uint64_t base_revision{};
    ox::Sha256Hex anchored_sha256{};
    ox::Blob host_revision_token;
    ox::Blob target_part_uri;
    openxml_live_event_fn event_callback{};
    void* event_context{};
    bool detached{};

    explicit openxml_session_t(ox::Environment& e) noexcept : env(e) {}
    ~openxml_session_t() {
        NodePin<openxml_doc_t> dropped_owned;
        openxml_doc_t* clear_weak = nullptr;
        {
            std::lock_guard lock(gate);
            detached = true;
            dropped_owned = std::move(owned_doc);
            clear_weak = std::exchange(weak_doc, nullptr);
        }
        if (dropped_owned) {
            std::lock_guard doc_lock(dropped_owned->gate);
            uint32_t expected = 2u;
            dropped_owned->live_claim.compare_exchange_strong(expected, 0u, std::memory_order_release);
        } else if (clear_weak) {
            Pin<openxml_doc_t> doc(clear_weak);
            if (doc) {
                std::lock_guard doc_lock(doc->gate);
                uint32_t expected = 1u;
                doc->live_claim.compare_exchange_strong(expected, 0u, std::memory_order_release);
            }
        }
    }
};

namespace {

struct ParsedOptions {
    ox::Text host_token{};
    ox::Text target_part{};
    openxml_live_event_fn callback{};
    void* context{};
    uint32_t host_kind{OPENXML_LIVE_HOST_KIND_GENERIC};
    uint32_t session_perms{OPENXML_SESSION_PERM_ALL};
    uint32_t host_perms{OPENXML_SESSION_PERM_ALL};
};

struct ParsedFence {
    ox::Text sha256{};
    ox::Text host_token{};
    bool has_host_token{};
    uint64_t expected_revision{};
    bool has_expected_revision{};
    uint32_t host_perms{};
    bool has_host_perms{};
};

int parse_session_options(const openxml_session_options_t* raw, ParsedOptions& out) noexcept {
    out = {};
    if (!raw) return OPENXML_OK;
    openxml_session_options_t copy{};
    if (int e = copy_input_prefix(raw, copy)) return e;
    if (copy.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    const uint64_t bits = copy.present_bits[0];
    if (bits & (UINT64_C(1) << 0)) {
        if (int e = validate_text(copy.host_revision_token)) return e;
        if (copy.host_revision_token.byte_len > 1024u) return OPENXML_ERR_INVALID_ARGUMENT;
        out.host_token = {copy.host_revision_token.ptr, copy.host_revision_token.byte_len};
    }
    if (bits & (UINT64_C(1) << 1)) {
        if (int e = validate_text(copy.target_part_uri)) return e;
        if (!copy.target_part_uri.byte_len || copy.target_part_uri.byte_len > 1024u) return OPENXML_ERR_INVALID_ARGUMENT;
        out.target_part = {copy.target_part_uri.ptr, copy.target_part_uri.byte_len};
    }
    if (bits & (UINT64_C(1) << 2)) {
#if UINTPTR_MAX == 0xFFFFFFFFu
        if (copy._ptr_pad_event_callback) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
#endif
        out.callback = copy.event_callback;
    }
    if (bits & (UINT64_C(1) << 3)) {
#if UINTPTR_MAX == 0xFFFFFFFFu
        if (copy._ptr_pad_event_context) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
#endif
        out.context = copy.event_context;
    }
    if (bits & (UINT64_C(1) << 4)) {
        if (copy.host_kind > OPENXML_LIVE_HOST_KIND_ONLYOFFICE) return OPENXML_ERR_INVALID_ARGUMENT;
        out.host_kind = copy.host_kind;
    }
    if (bits & (UINT64_C(1) << 5)) {
        if (copy.session_perms & ~OPENXML_SESSION_PERM_ALL) return OPENXML_ERR_INVALID_ARGUMENT;
        out.session_perms = copy.session_perms;
    }
    if (bits & (UINT64_C(1) << 6)) {
        if (copy.host_perms & ~OPENXML_SESSION_PERM_ALL) return OPENXML_ERR_INVALID_ARGUMENT;
        out.host_perms = copy.host_perms;
    }
    return OPENXML_OK;
}

int parse_host_fence(const openxml_host_fence_t* raw, ParsedFence& out) noexcept {
    out = {};
    if (!raw) return OPENXML_ERR_INVALID_ARGUMENT;
    openxml_host_fence_t copy{};
    if (int e = copy_input_prefix(raw, copy)) return e;
    if (copy.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (int e = validate_text(copy.canonical_range_sha256)) return e;
    out.sha256 = {copy.canonical_range_sha256.ptr, copy.canonical_range_sha256.byte_len};
    if (!is_valid_sha256_hex(out.sha256)) return OPENXML_ERR_INVALID_ARGUMENT;
    const uint64_t bits = copy.present_bits[0];
    if (bits & (UINT64_C(1) << 0)) {
        if (int e = validate_text(copy.host_revision_token)) return e;
        if (copy.host_revision_token.byte_len > 1024u) return OPENXML_ERR_INVALID_ARGUMENT;
        out.host_token = {copy.host_revision_token.ptr, copy.host_revision_token.byte_len};
        out.has_host_token = true;
    }
    if (bits & (UINT64_C(1) << 1)) {
        out.expected_revision = copy.expected_revision;
        out.has_expected_revision = true;
    }
    if (bits & (UINT64_C(1) << 2)) {
        if (copy.host_perms & ~OPENXML_SESSION_PERM_ALL) return OPENXML_ERR_INVALID_ARGUMENT;
        out.host_perms = copy.host_perms;
        out.has_host_perms = true;
    }
    return OPENXML_OK;
}

uint32_t compute_doc_perms(const openxml_doc_t& doc) noexcept {
    if (!doc.writer.readable()) return 0u;
    if (!doc.writer.writable()) return OPENXML_SESSION_PERM_READ;
    return OPENXML_SESSION_PERM_ALL;
}

struct SessionEvent {
    openxml_live_event_fn fn{};
    void* ctx{};
};

void emit_event(SessionEvent ev, openxml_session_t* session, uint32_t kind, uint64_t revision) noexcept {
    if (ev.fn) ev.fn(ev.ctx, session, kind, revision);
}

struct ResolvedDoc {
    NodePin<openxml_doc_t> owned;
    std::optional<Pin<openxml_doc_t>> weak;
    openxml_doc_t* ptr() const noexcept {
        if (owned) return &(*owned);
        if (weak && *weak) return &(**weak);
        return nullptr;
    }
    uintptr_t id() const noexcept {
        if (owned) return owned.id();
        if (weak && *weak) return weak->id();
        return 0;
    }
};

// Never holds session.gate while pinning Bucket::gate or acquiring doc->gate.
int resolve_doc_pinned(openxml_session_t& session, ResolvedDoc& out) noexcept {
    out.owned.reset();
    out.weak.reset();
    openxml_doc_t* weak_target = nullptr;
    bool is_take = false;
    {
        std::lock_guard lock(session.gate);
        if (session.detached) return OPENXML_ERR_DOC_DETACHED;
        is_take = (session.attach_mode == OPENXML_SESSION_ATTACH_MODE_TAKE);
        if (is_take) {
            if (!session.owned_doc) return OPENXML_ERR_DOC_DETACHED;
            out.owned = session.owned_doc.clone();
            return OPENXML_OK;
        }
        weak_target = session.weak_doc;
        if (!weak_target) {
            session.detached = true;
            return OPENXML_ERR_DOC_DETACHED;
        }
    }
    out.weak.emplace(weak_target);
    if (!*out.weak) {
        std::lock_guard lock(session.gate);
        session.detached = true;
        session.weak_doc = nullptr;
        return OPENXML_ERR_DOC_DETACHED;
    }
    std::lock_guard lock(session.gate);
    if (session.detached) return OPENXML_ERR_DOC_DETACHED;
    return OPENXML_OK;
}

using LiveOperation = openxml_doc_t::LiveOperation;

// The caller holds pins for both objects throughout. Lock order for a joint
// transition is doc.gate -> session.gate. No registry lock spans a transition.
// Detach is terminal. While draining, keep the claim so another session cannot
// enter the host for this document until the previous callback has returned.
class LiveReservation {
    openxml_session_t& session_;
    openxml_doc_t& doc_;
    bool active_{};
public:
    LiveReservation(openxml_session_t& session, openxml_doc_t& doc) noexcept
        : session_(session), doc_(doc) {}
    LiveReservation(const LiveReservation&) = delete;
    LiveReservation& operator=(const LiveReservation&) = delete;
    ~LiveReservation() {
        if (!active_) return;
        std::lock_guard doc_lock(doc_.gate);
        std::lock_guard lock(session_.gate);
        finish_locked();
    }
    void begin_locked(LiveOperation op) noexcept {
        doc_.live_operation = op;
        active_ = true;
    }
    void finish_locked() noexcept {
        doc_.live_operation = LiveOperation::Idle;
        if (session_.detached) doc_.live_claim.store(0u, std::memory_order_release);
        active_ = false;
    }
};

int verify_fence_locked(const openxml_session_t& session, const ParsedFence& fence,
                        uint64_t doc_rev, bool check_anchor_sha) noexcept {
    if (session.host_revision_token) {
        if (!fence.has_host_token || fence.host_token != session.host_revision_token.text()) {
            return OPENXML_ERR_HOST_FENCE_CONFLICT;
        }
    }
    if (fence.has_expected_revision && fence.expected_revision != doc_rev) {
        return OPENXML_ERR_HOST_FENCE_CONFLICT;
    }
    if (check_anchor_sha) {
        const ox::Text anchored(session.anchored_sha256.data(), session.anchored_sha256.size());
        if (!sha256_hex_equal(fence.sha256, anchored)) {
            return OPENXML_ERR_HOST_FENCE_CONFLICT;
        }
    }
    return OPENXML_OK;
}

int open_session(openxml_doc_t* doc_key, const openxml_session_options_t* raw_opts,
                 bool take_mode, openxml_session_t** out) noexcept {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (!doc_key) return OPENXML_ERR_INVALID_ARGUMENT;

    ParsedOptions opts{};
    if (int e = parse_session_options(raw_opts, opts)) return e;

    Pin<openxml_doc_t> doc(doc_key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;

    const uint32_t claim_value = take_mode ? 2u : 1u;
    uint64_t base_rev = 0;
    {
        std::lock_guard doc_lock(doc->gate);
        if (!doc->writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
        if (doc->writer.state() != ox::WriteState::Ready) return OPENXML_ERR_TX_CONFLICT;
        uint32_t expected_claim = 0u;
        if (!doc->live_claim.compare_exchange_strong(expected_claim, claim_value, std::memory_order_acq_rel)) {
            return OPENXML_ERR_TX_CONFLICT;
        }
        base_rev = doc->revision;
    }

    struct PendingClaim {
        openxml_doc_t& doc;
        bool transferred{};
        ~PendingClaim() {
            if (transferred) return;
            std::lock_guard lock(doc.gate);
            doc.live_claim.store(0u, std::memory_order_release);
        }
    } claim{*doc};

    auto& env = doc->env;
    auto mem = env.memory.allocate(ox::Budget::shared_baseline, sizeof(Node<openxml_session_t>));
    if (!mem) return status(mem.error());
    auto* node = std::construct_at(static_cast<Node<openxml_session_t>*>(*mem), ox::Budget::shared_baseline, env);
    node->lease_count(env).fetch_add(1, std::memory_order_relaxed);
    auto& s = node->object;
    s.doc_root_id = doc.id();
    s.attach_mode = take_mode ? OPENXML_SESSION_ATTACH_MODE_TAKE : OPENXML_SESSION_ATTACH_MODE_ATTACH;
    s.host_kind = opts.host_kind;
    s.session_perms = opts.session_perms;
    s.host_perms = opts.host_perms;
    s.base_revision = base_rev;
    s.event_callback = opts.callback;
    s.event_context = opts.context;

    if (!opts.host_token.empty()) {
        auto tok = env.blobs.copy(opts.host_token, ox::Budget::shared_baseline);
        if (!tok) {
            node->drop();
            return status(tok.error());
        }
        s.host_revision_token = std::move(*tok);
    }
    if (!opts.target_part.empty()) {
        auto uri = env.blobs.copy(opts.target_part, ox::Budget::shared_baseline);
        if (!uri) {
            node->drop();
            return status(uri.error());
        }
        s.target_part_uri = std::move(*uri);
    }

    // The claim excludes writers until transfer or rollback. Reject failed
    // allocations before any whole-package work and hash outside doc.gate.
    auto digest = doc->canonical_range_sha256(s.target_part_uri.text(), {});
    if (!digest) {
        node->drop();
        return status(digest.error());
    }
    s.anchored_sha256 = *digest;

    const uintptr_t session_id = registry.issue();
    if (!session_id) {
        node->drop();
        return OPENXML_ERR_BUDGET_EXCEEDED;
    }

    if (take_mode) {
        Node<openxml_doc_t>* extracted = extract<openxml_doc_t>(doc_key);
        if (!extracted) {
            node->drop();
            return OPENXML_ERR_DOC_DETACHED;
        }
        s.owned_doc = NodePin<openxml_doc_t>(extracted, false);
    } else {
        s.weak_doc = doc_key;
    }

    claim.transferred = true;
    openxml_session_t* handle = node->publish_with_id(session_id);
    *out = handle;
    emit_event({opts.callback, opts.context}, handle, OPENXML_LIVE_EVENT_KIND_ATTACHED, base_rev);
    return OPENXML_OK;
}

int detach_internal(openxml_session_t* key, bool fire_event) noexcept {
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin<openxml_session_t> session(key);
    if (!session) return OPENXML_ERR_STALE_LOCATOR;

    ResolvedDoc resolved;
    if (int e = resolve_doc_pinned(*session, resolved)) return e;
    auto& doc = *resolved.ptr();
    NodePin<openxml_doc_t> dropped_owned;
    SessionEvent ev{};
    uint64_t rev = 0;
    {
        std::lock_guard doc_lock(doc.gate);
        std::lock_guard lock(session->gate);
        if (session->detached) return OPENXML_ERR_DOC_DETACHED;
        session->detached = true;
        dropped_owned = std::move(session->owned_doc);
        session->weak_doc = nullptr;
        if (doc.live_operation == LiveOperation::Idle)
            doc.live_claim.store(0u, std::memory_order_release);
        ev = {session->event_callback, session->event_context};
        rev = session->base_revision;
    }
    if (fire_event) emit_event(ev, key, OPENXML_LIVE_EVENT_KIND_DETACHED, rev);
    return OPENXML_OK;
}

} // namespace

extern "C" {

int32_t openxml_session_take(openxml_doc_t* doc, const openxml_session_options_t* options, openxml_session_t** out) {
    return open_session(doc, options, true, out);
}

int32_t openxml_session_attach(openxml_doc_t* doc, const openxml_session_options_t* options, openxml_session_t** out) {
    return open_session(doc, options, false, out);
}

int32_t openxml_session_detach(openxml_session_t* session) {
    return detach_internal(session, true);
}

void openxml_session_release(openxml_session_t* session) {
    if (!session) return;
    (void)detach_internal(session, false);
    (void)revoke(session);
}

int32_t openxml_session_info(const openxml_session_t* key, openxml_session_info_t* out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    constexpr size_t min_size = offsetof(openxml_session_info_t, present_bits) + sizeof(out->present_bits);
    const uint32_t caller_size = out->hdr.struct_size;
    if (caller_size < min_size || out->hdr.flags || out->hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (has_unknown_bits(out->present_bits, UINT64_C(0x7FF))) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (caller_size >= offsetof(openxml_session_info_t, reserved_flags) + sizeof(out->reserved_flags) &&
        out->reserved_flags)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;

    Pin<openxml_session_t> session(key);
    if (!session) return OPENXML_ERR_STALE_LOCATOR;

    uint64_t base_rev = 0;
    uint32_t attach_mode = 0;
    uint32_t host_kind = 0;
    uint32_t session_perms = 0;
    uint32_t host_perms = 0;
    bool has_host_token = false;
    bool is_detached = false;
    uint64_t doc_rev = 0;
    uint32_t doc_session = OPENXML_SESSION_PACKAGE;
    uint32_t doc_perms = 0u;
    ResolvedDoc resolved;
    const bool attached = resolve_doc_pinned(*session, resolved) == OPENXML_OK;
    {
        std::unique_lock<std::mutex> doc_lock;
        if (attached) doc_lock = std::unique_lock(resolved.ptr()->gate);
        std::lock_guard lock(session->gate);
        base_rev = session->base_revision;
        attach_mode = session->attach_mode;
        host_kind = session->host_kind;
        session_perms = session->session_perms;
        host_perms = session->host_perms;
        has_host_token = bool(session->host_revision_token);
        is_detached = !attached || session->detached;
        doc_rev = base_rev;
        if (!is_detached) {
            doc_rev = resolved.ptr()->revision;
            doc_session = resolved.ptr()->fragment ? OPENXML_SESSION_FRAGMENT : OPENXML_SESSION_PACKAGE;
            doc_perms = compute_doc_perms(*resolved.ptr());
        }
    }

    const uint32_t effective_perms = is_detached ? 0u : (doc_perms & session_perms & host_perms);

    openxml_session_info_t full{};
    full.hdr.struct_size = std::min<uint32_t>(caller_size, static_cast<uint32_t>(sizeof(full)));
    full.hdr.abi_minor = OPENXML_ABI_MINOR;
    if (caller_size >= offsetof(openxml_session_info_t, doc_revision) + sizeof(full.doc_revision)) {
        full.doc_revision = doc_rev;
        full.present_bits[0] |= UINT64_C(1) << 0;
    }
    if (caller_size >= offsetof(openxml_session_info_t, base_revision) + sizeof(full.base_revision)) {
        full.base_revision = base_rev;
        full.present_bits[0] |= UINT64_C(1) << 1;
    }
    if (caller_size >= offsetof(openxml_session_info_t, attach_mode) + sizeof(full.attach_mode)) {
        full.attach_mode = attach_mode;
        full.present_bits[0] |= UINT64_C(1) << 2;
    }
    if (caller_size >= offsetof(openxml_session_info_t, host_kind) + sizeof(full.host_kind)) {
        full.host_kind = host_kind;
        full.present_bits[0] |= UINT64_C(1) << 3;
    }
    if (caller_size >= offsetof(openxml_session_info_t, doc_session) + sizeof(full.doc_session)) {
        full.doc_session = doc_session;
        full.present_bits[0] |= UINT64_C(1) << 4;
    }
    if (caller_size >= offsetof(openxml_session_info_t, doc_perms) + sizeof(full.doc_perms)) {
        full.doc_perms = doc_perms;
        full.present_bits[0] |= UINT64_C(1) << 5;
    }
    if (caller_size >= offsetof(openxml_session_info_t, session_perms) + sizeof(full.session_perms)) {
        full.session_perms = session_perms;
        full.present_bits[0] |= UINT64_C(1) << 6;
    }
    if (caller_size >= offsetof(openxml_session_info_t, host_perms) + sizeof(full.host_perms)) {
        full.host_perms = host_perms;
        full.present_bits[0] |= UINT64_C(1) << 7;
    }
    if (caller_size >= offsetof(openxml_session_info_t, effective_perms) + sizeof(full.effective_perms)) {
        full.effective_perms = effective_perms;
        full.present_bits[0] |= UINT64_C(1) << 8;
    }
    if (caller_size >= offsetof(openxml_session_info_t, detached) + sizeof(full.detached)) {
        full.detached = is_detached ? 1u : 0u;
        full.present_bits[0] |= UINT64_C(1) << 9;
    }
    if (caller_size >= offsetof(openxml_session_info_t, has_host_token) + sizeof(full.has_host_token)) {
        full.has_host_token = has_host_token ? 1u : 0u;
        full.present_bits[0] |= UINT64_C(1) << 10;
    }
    write_extensible_output(out, caller_size, full);
    return OPENXML_OK;
}

int32_t openxml_session_restrict_perms(openxml_session_t* key, uint32_t allowed_perms) {
    if (allowed_perms & ~OPENXML_SESSION_PERM_ALL) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin<openxml_session_t> session(key);
    if (!session) return OPENXML_ERR_STALE_LOCATOR;
    ResolvedDoc resolved;
    if (int e = resolve_doc_pinned(*session, resolved)) return e;
    uint64_t rev = 0;
    SessionEvent ev{};
    {
        std::lock_guard doc_lock(resolved.ptr()->gate);
        std::lock_guard lock(session->gate);
        if (session->detached) return OPENXML_ERR_DOC_DETACHED;
        if (resolved.ptr()->live_operation != LiveOperation::Idle) return OPENXML_ERR_TX_CONFLICT;
        rev = resolved.ptr()->revision;
        session->session_perms &= allowed_perms;
        ev = {session->event_callback, session->event_context};
    }
    emit_event(ev, key, OPENXML_LIVE_EVENT_KIND_PERMS_RESTRICTED, rev);
    return OPENXML_OK;
}

int32_t openxml_session_canonical_sha256(const openxml_session_t* key, char* hex, uint32_t capacity) {
    if (!hex || capacity < 65u) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin<openxml_session_t> session(key);
    if (!session) return OPENXML_ERR_STALE_LOCATOR;
    ResolvedDoc resolved;
    if (int e = resolve_doc_pinned(*session, resolved)) return e;
    auto& doc = *resolved.ptr();
    ox::ImmutableRenderSnapshot snapshot(doc.env);
    std::unique_lock doc_lock(doc.gate);
    {
        std::lock_guard lock(session->gate);
        if (session->detached) return OPENXML_ERR_DOC_DETACHED;
        if (!doc.writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
    }
    // Preserve the read contract even with a zero pin budget. In that case
    // the gate alone keeps the revision stable for the duration of the hash.
    const ox::Document* image = &doc;
    if (auto r = snapshot.pin(doc, resolved.id()); r) {
        image = &snapshot.image();
        doc_lock.unlock();
    } else if (r.error() != ox::InternalError::ViewPinBudget &&
               r.error() != ox::InternalError::BudgetExceeded) {
        return status(r.error());
    }
    auto sha = image->canonical_range_sha256(session->target_part_uri.text(), {});
    if (!sha) return status(sha.error());
    std::memcpy(hex, sha->data(), sha->size());
    hex[64] = '\0';
    return OPENXML_OK;
}

int32_t openxml_session_check_fence(const openxml_session_t* key, const openxml_host_fence_t* raw_fence) {
    ParsedFence fence{};
    if (int e = parse_host_fence(raw_fence, fence)) return e;
    Pin<openxml_session_t> session(key);
    if (!session) return OPENXML_ERR_STALE_LOCATOR;
    ResolvedDoc resolved;
    if (int e = resolve_doc_pinned(*session, resolved)) return e;
    std::lock_guard doc_lock(resolved.ptr()->gate);
    std::lock_guard lock(session->gate);
    if (session->detached) return OPENXML_ERR_DOC_DETACHED;
    if (!resolved.ptr()->writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
    return verify_fence_locked(*session, fence, resolved.ptr()->revision, true);
}

int32_t openxml_session_sync_fence(openxml_session_t* key, const openxml_host_fence_t* raw_fence) {
    ParsedFence fence{};
    if (int e = parse_host_fence(raw_fence, fence)) return e;
    Pin<openxml_session_t> session(key);
    if (!session) return OPENXML_ERR_STALE_LOCATOR;
    ResolvedDoc resolved;
    if (int e = resolve_doc_pinned(*session, resolved)) return e;
    auto& doc = *resolved.ptr();
    LiveReservation reservation(*session, doc);
    uint64_t doc_rev{};
    {
        std::lock_guard doc_lock(doc.gate);
        std::lock_guard lock(session->gate);
        if (session->detached) return OPENXML_ERR_DOC_DETACHED;
        if (doc.live_operation != LiveOperation::Idle) return OPENXML_ERR_TX_CONFLICT;
        if (!doc.writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
        doc_rev = doc.revision;
        if (fence.has_expected_revision && fence.expected_revision != doc_rev)
            return OPENXML_ERR_HOST_FENCE_CONFLICT;
        reservation.begin_locked(LiveOperation::Syncing);
    }
    auto digest = doc.canonical_range_sha256(session->target_part_uri.text(), {});
    if (!digest) return status(digest.error());
    if (!sha256_hex_equal(fence.sha256, {digest->data(), digest->size()}))
        return OPENXML_ERR_HOST_FENCE_CONFLICT;
    ox::Blob new_token;
    if (fence.has_host_token && !fence.host_token.empty()) {
        auto tok = session->env.blobs.copy(fence.host_token, ox::Budget::shared_baseline);
        if (!tok) return status(tok.error());
        new_token = std::move(*tok);
    }
    ResolvedDoc still_attached;
    if (int e = resolve_doc_pinned(*session, still_attached)) return e;
    SessionEvent ev{};
    {
        std::lock_guard doc_lock(doc.gate);
        std::lock_guard lock(session->gate);
        if (session->detached) return OPENXML_ERR_DOC_DETACHED;
        session->anchored_sha256 = *digest;
        session->base_revision = doc_rev;
        if (fence.has_host_token) session->host_revision_token = std::move(new_token);
        if (fence.has_host_perms) session->host_perms &= fence.host_perms;
        reservation.finish_locked();
        ev = {session->event_callback, session->event_context};
    }
    emit_event(ev, key, OPENXML_LIVE_EVENT_KIND_FENCE_UPDATED, doc_rev);
    return OPENXML_OK;
}

int32_t openxml_session_view_acquire(const openxml_session_t* key, openxml_view_t** out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    Pin<openxml_session_t> session(key);
    if (!session) return OPENXML_ERR_STALE_LOCATOR;
    ResolvedDoc resolved;
    if (int e = resolve_doc_pinned(*session, resolved)) return e;
    std::lock_guard doc_lock(resolved.ptr()->gate);
    {
        std::lock_guard lock(session->gate);
        if (session->detached) return OPENXML_ERR_DOC_DETACHED;
        if (!resolved.ptr()->writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
        const auto effective = compute_doc_perms(*resolved.ptr()) & session->session_perms & session->host_perms;
        if ((effective & OPENXML_SESSION_PERM_READ) == 0u) return OPENXML_ERR_READ_ONLY;
    }
    return acquire_initialized(resolved.ptr()->env, ox::Budget::pinned_views, out, [&](openxml_view_t& view) {
        return status(view.snapshot.pin(*resolved.ptr(), resolved.id()));
    }, resolved.ptr()->env);
}

int32_t openxml_session_cmd_exec(openxml_session_t* key, const openxml_host_fence_t* raw_fence,
                                 uint32_t op_id, const void* req, void* out_receipt,
                                 openxml_error_t** out_err, const openxml_cancel_t* cancel) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;
    ParsedFence fence{};
    if (raw_fence) {
        if (int e = parse_host_fence(raw_fence, fence)) return e;
    }
    Pin<openxml_session_t> session(key);
    if (!session) return OPENXML_ERR_STALE_LOCATOR;
    ResolvedDoc resolved;
    if (int e = resolve_doc_pinned(*session, resolved)) return e;

    uint32_t required_perm = OPENXML_SESSION_PERM_WRITE;
    if (op_id == OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML) {
        required_perm |= OPENXML_SESSION_PERM_RAW_XML;
    }
    struct PrecheckState {
        openxml_session_t* session;
        const openxml_host_fence_t* raw_fence;
        const ParsedFence* fence;
        uint32_t required_perm;
        SessionEvent* ev;
    };
    SessionEvent ev{};
    PrecheckState state{&*session, raw_fence, &fence, required_perm, &ev};
    SessionExecContext exec_ctx{};
    exec_ctx.precheck = [](void* ctx, const openxml_doc_t& doc, uint64_t doc_rev) noexcept -> int {
        auto& st = *static_cast<PrecheckState*>(ctx);
        const uint32_t doc_perms = compute_doc_perms(doc);
        std::lock_guard lock(st.session->gate);
        if (st.session->detached) return OPENXML_ERR_DOC_DETACHED;
        if (st.session->weak_doc && !Pin<openxml_doc_t>(st.session->weak_doc))
            return OPENXML_ERR_DOC_DETACHED;
        if (doc.live_operation != LiveOperation::Idle) return OPENXML_ERR_TX_CONFLICT;
        const uint32_t effective = doc_perms & st.session->session_perms & st.session->host_perms;
        if ((effective & st.required_perm) != st.required_perm) return OPENXML_ERR_READ_ONLY;
        if (st.raw_fence) {
            if (int e = verify_fence_locked(*st.session, *st.fence, doc_rev, true)) return e;
        }
        *st.ev = {st.session->event_callback, st.session->event_context};
        return OPENXML_OK;
    };
    exec_ctx.precheck_ctx = &state;

    const int rc = exec_document_command(*resolved.ptr(), nullptr, op_id, req, out_receipt,
                                         out_err, cancel, &exec_ctx);
    if (exec_ctx.committed_revision)
        emit_event(ev, key, OPENXML_LIVE_EVENT_KIND_COMMITTED, *exec_ctx.committed_revision);
    return rc;
}

int32_t openxml_session_publish_patch(openxml_session_t* key, const openxml_host_fence_t* raw_fence,
                                      openxml_live_apply_fn apply_fn, void* apply_context,
                                      openxml_live_patch_info_t* out_info,
                                      openxml_blob_lease_t** out_payload,
                                      openxml_result_t** out_intent,
                                      openxml_error_t** out_err,
                                      const openxml_cancel_t* cancel) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (out_info && !aligned(out_info)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_payload && !aligned(out_payload)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_intent && !aligned(out_intent)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_payload) *out_payload = nullptr;
    if (out_intent) *out_intent = nullptr;
    if (!key || !raw_fence) return OPENXML_ERR_INVALID_ARGUMENT;
    uint32_t out_info_size = 0;
    if (out_info) {
        constexpr size_t min_size = offsetof(openxml_live_patch_info_t, present_bits) + sizeof(out_info->present_bits);
        out_info_size = out_info->hdr.struct_size;
        if (out_info_size < min_size || out_info->hdr.flags || out_info->hdr.abi_minor > OPENXML_ABI_MINOR)
            return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        if (has_unknown_bits(out_info->present_bits, UINT64_C(0x7F)))
            return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    }

    ParsedFence fence{};
    if (int e = parse_host_fence(raw_fence, fence)) return e;
    Pin<openxml_session_t> session(key);
    if (!session) return OPENXML_ERR_STALE_LOCATOR;
    ResolvedDoc resolved;
    if (int e = resolve_doc_pinned(*session, resolved)) return e;

    Cancellation token(cancel, session->env);
    if (int e = token.check()) return e;

    auto& doc = *resolved.ptr();
    LiveReservation reservation(*session, doc);
    openxml_live_patch_info_t info{};
    ox::Sha256Hex new_sha{};
    SessionEvent ev{};
    struct Outputs {
        openxml_blob_lease_t* payload{};
        openxml_result_t* intent{};
        ~Outputs() {
            if (payload) revoke(payload);
            if (intent) revoke(intent);
        }
    } outputs;
    {
        // A private snapshot needs no public token. Pin the exact revision
        // whose fence was checked and drop it before entering the host.
        openxml_view_t view(session->env);
        uint64_t base_rev{};
        ox::Sha256Hex anchored_sha{};
        ox::Blob token_copy;
        {
            std::lock_guard doc_lock(doc.gate);
            {
                std::lock_guard lock(session->gate);
                if (session->detached) return OPENXML_ERR_DOC_DETACHED;
                if (apply_fn && doc.live_operation != LiveOperation::Idle) return OPENXML_ERR_TX_CONFLICT;
                if (!doc.writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
                const uint32_t required = apply_fn ? OPENXML_SESSION_PERM_STAGE : OPENXML_SESSION_PERM_READ;
                const auto effective = compute_doc_perms(doc) & session->session_perms & session->host_perms;
                if ((effective & required) != required) return OPENXML_ERR_READ_ONLY;
                if (int e = verify_fence_locked(*session, fence, doc.revision, true)) return e;
                if (apply_fn) reservation.begin_locked(LiveOperation::Publishing);
                base_rev = session->base_revision;
                anchored_sha = session->anchored_sha256;
                token_copy = session->host_revision_token;
                ev = {session->event_callback, session->event_context};
            }
            if (auto r = view.snapshot.pin(doc, resolved.id()); !r) return status(r.error());
        }
        if (int e = materialize_live_patch_intent(
                view, token_copy.text(), base_rev, fence.sha256, session->target_part_uri.text(),
                true, &anchored_sha, &info, (out_payload || apply_fn) ? &outputs.payload : nullptr,
                out_intent ? &outputs.intent : nullptr, token.get(), &new_sha)) return e;
    }

    if (apply_fn) {
        const void* data = nullptr;
        uint64_t length = 0;
        if (outputs.payload) {
            if (int e = openxml_blob_data(outputs.payload, &data, &length)) return e;
        }
        if (int e = token.check()) return e;
        // Revalidate weak attachment at dispatch and completion. The pins keep
        // storage alive even if the host releases the session or its document.
        ResolvedDoc at_dispatch;
        if (int e = resolve_doc_pinned(*session, at_dispatch)) return e;
        if (int e = apply_fn(apply_context, key, info.patch_kind, data, length)) return e;
        ResolvedDoc at_completion;
        if (int e = resolve_doc_pinned(*session, at_completion)) return e;
        {
            std::lock_guard doc_lock(doc.gate);
            std::lock_guard lock(session->gate);
            if (session->detached) return OPENXML_ERR_DOC_DETACHED;
            // Only sync can replace the host token, and it cannot overlap
            // this reservation. A successful apply keeps that same token.
            session->base_revision = info.target_revision;
            session->anchored_sha256 = new_sha;
            reservation.finish_locked();
        }
        emit_event(ev, key, OPENXML_LIVE_EVENT_KIND_PATCH_APPLIED, info.target_revision);
    }

    if (out_info) {
        openxml_live_patch_info_t out_full{};
        out_full.hdr.struct_size = std::min<uint32_t>(out_info_size, static_cast<uint32_t>(sizeof(out_full)));
        out_full.hdr.abi_minor = OPENXML_ABI_MINOR;
        if (out_info_size >= offsetof(openxml_live_patch_info_t, base_revision) + sizeof(out_full.base_revision)) {
            out_full.base_revision = info.base_revision;
            out_full.present_bits[0] |= UINT64_C(1) << 0;
        }
        if (out_info_size >= offsetof(openxml_live_patch_info_t, target_revision) + sizeof(out_full.target_revision)) {
            out_full.target_revision = info.target_revision;
            out_full.present_bits[0] |= UINT64_C(1) << 1;
        }
        if (out_info_size >= offsetof(openxml_live_patch_info_t, payload_bytes) + sizeof(out_full.payload_bytes)) {
            out_full.payload_bytes = info.payload_bytes;
            out_full.present_bits[0] |= UINT64_C(1) << 2;
        }
        if (out_info_size >= offsetof(openxml_live_patch_info_t, patch_kind) + sizeof(out_full.patch_kind)) {
            out_full.patch_kind = info.patch_kind;
            out_full.present_bits[0] |= UINT64_C(1) << 3;
        }
        if (out_info_size >= offsetof(openxml_live_patch_info_t, change_scope) + sizeof(out_full.change_scope)) {
            out_full.change_scope = info.change_scope;
            out_full.present_bits[0] |= UINT64_C(1) << 4;
        }
        if (out_info_size >= offsetof(openxml_live_patch_info_t, changed_part_count) + sizeof(out_full.changed_part_count)) {
            out_full.changed_part_count = info.changed_part_count;
            out_full.present_bits[0] |= UINT64_C(1) << 5;
        }
        if (out_info_size >= offsetof(openxml_live_patch_info_t, fence_verified) + sizeof(out_full.fence_verified)) {
            out_full.fence_verified = info.fence_verified;
            out_full.present_bits[0] |= UINT64_C(1) << 6;
        }
        write_extensible_output(out_info, out_info_size, out_full);
    }
    if (out_payload) *out_payload = std::exchange(outputs.payload, nullptr);
    if (out_intent) *out_intent = std::exchange(outputs.intent, nullptr);
    return OPENXML_OK;
}

} // extern "C"
