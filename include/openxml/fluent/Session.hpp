/// @file Session.hpp
/// @brief RAII wrapper for the OpenXML Live host session bridge over openxml_session.h.
#pragma once

#include <openxml/c/openxml_session.h>
#include <openxml/fluent/Document.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace openxml::fluent {

/// @brief Builder for dual-factor host fences.
class HostFence {
public:
    explicit HostFence(std::string_view canonical_sha256) {
        openxml_host_fence_init(&fence_);
        sha_copy_ = std::string(canonical_sha256);
        openxml_host_fence_set_sha256(&fence_, to_str(sha_copy_));
    }

    HostFence(const HostFence& other)
        : fence_(other.fence_), sha_copy_(other.sha_copy_), token_copy_(other.token_copy_) {
        rebind();
    }

    auto operator=(const HostFence& other) -> HostFence& {
        if (this != &other) {
            *this = HostFence(other);
        }
        return *this;
    }

    HostFence(HostFence&& other) noexcept
        : fence_(other.fence_),
          sha_copy_(std::move(other.sha_copy_)),
          token_copy_(std::move(other.token_copy_)) {
        rebind();
        other.rebind();
    }

    auto operator=(HostFence&& other) noexcept -> HostFence& {
        if (this != &other) {
            fence_ = other.fence_;
            sha_copy_ = std::move(other.sha_copy_);
            token_copy_ = std::move(other.token_copy_);
            rebind();
            other.rebind();
        }
        return *this;
    }

    auto host_token(std::string_view token) -> HostFence& {
        token_copy_ = std::string(token);
        openxml_host_fence_set_host_token(&fence_, to_str(token_copy_));
        return *this;
    }

    auto expected_revision(uint64_t rev) noexcept -> HostFence& {
        openxml_host_fence_set_expected_revision(&fence_, rev);
        return *this;
    }

    auto host_perms(uint32_t perms) noexcept -> HostFence& {
        openxml_host_fence_set_host_perms(&fence_, perms);
        return *this;
    }

    [[nodiscard]] auto raw() const noexcept -> const openxml_host_fence_t* { return &fence_; }

private:
    void rebind() noexcept {
        fence_.canonical_range_sha256 = to_str(sha_copy_);
        if ((fence_.present_bits[0] & (UINT64_C(1) << 0)) != 0) {
            fence_.host_revision_token = to_str(token_copy_);
        }
    }

    openxml_host_fence_t fence_{};
    std::string sha_copy_;
    std::string token_copy_;
};

inline auto detail::ExecTarget::for_session(openxml_session_t* session, const HostFence& fence) -> ExecTarget {
    auto snapshot = std::make_shared<const HostFence>(fence);
    return {nullptr, nullptr, session, {snapshot, snapshot->raw()}};
}

/// @brief Result of LiveSession::publish_patch.
struct LivePatchResult {
    openxml_live_patch_info_t info{};
    BlobLease payload;
    ValueTree intent;
};

/// @brief RAII wrapper over openxml_session_t* (move-only, double-release safe).
class LiveSession {
public:
    LiveSession() noexcept = default;
    explicit LiveSession(openxml_session_t* raw, detail::EnvRef env_anchor = {}) noexcept
        : env_anchor_(std::move(env_anchor)), ptr_(raw) {}
    LiveSession(const LiveSession&) = delete;
    auto operator=(const LiveSession&) -> LiveSession& = delete;

    LiveSession(LiveSession&& other) noexcept
        : env_anchor_(std::move(other.env_anchor_)), ptr_(std::exchange(other.ptr_, nullptr)) {}
    auto operator=(LiveSession&& other) noexcept -> LiveSession& {
        if (this != &other) {
            reset();
            env_anchor_ = std::move(other.env_anchor_);
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    ~LiveSession() { reset(); }

    void reset(openxml_session_t* raw = nullptr, detail::EnvRef env_anchor = {}) noexcept {
        if (ptr_) {
            openxml_session_release(ptr_);
        }
        ptr_ = raw;
        env_anchor_ = raw ? std::move(env_anchor) : detail::EnvRef{};
    }

    [[nodiscard]] auto get() const noexcept -> openxml_session_t* { return ptr_; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    [[nodiscard]] static auto take(Document& doc, const openxml_session_options_t* options = nullptr)
        -> Result<LiveSession> {
        auto anchor = doc.env_anchor();
        openxml_session_t* raw = nullptr;
        const auto rc = openxml_session_take(doc.get(), options, &raw);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return LiveSession(raw, std::move(anchor));
    }

    [[nodiscard]] static auto attach(Document& doc, const openxml_session_options_t* options = nullptr)
        -> Result<LiveSession> {
        auto anchor = doc.env_anchor();
        openxml_session_t* raw = nullptr;
        const auto rc = openxml_session_attach(doc.get(), options, &raw);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return LiveSession(raw, std::move(anchor));
    }

    [[nodiscard]] auto detach() -> Status {
        if (!ptr_) return {};
        const auto rc = openxml_session_detach(ptr_);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return {};
    }

    [[nodiscard]] auto info() const -> Result<openxml_session_info_t> {
        openxml_session_info_t out{};
        openxml_session_info_init(&out);
        const auto rc = openxml_session_info(ptr_, &out);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return out;
    }

    [[nodiscard]] auto restrict_perms(uint32_t allowed_perms) -> Status {
        const auto rc = openxml_session_restrict_perms(ptr_, allowed_perms);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return {};
    }

    [[nodiscard]] auto canonical_sha256() const -> Result<std::string> {
        char buf[65]{};
        const auto rc = openxml_session_canonical_sha256(ptr_, buf, static_cast<uint32_t>(sizeof(buf)));
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return std::string(buf);
    }

    [[nodiscard]] auto check_fence(const HostFence& fence) const -> Status {
        const auto rc = openxml_session_check_fence(ptr_, fence.raw());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return {};
    }

    [[nodiscard]] auto sync_fence(const HostFence& fence) -> Status {
        const auto rc = openxml_session_sync_fence(ptr_, fence.raw());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return {};
    }

    [[nodiscard]] auto acquire_view() const -> Result<ReadView> {
        openxml_view_t* v = nullptr;
        const auto rc = openxml_session_view_acquire(ptr_, &v);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return ReadView(v, env_anchor_);
    }

    template <detail::EditRequest Req>
    [[nodiscard]] auto exec(const HostFence& fence, const Req& req,
                            const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return exec(fence, detail::operation<Req>::id, req, cancel);
    }

    template <typename Req>
    [[nodiscard]] auto exec(const HostFence& fence, uint32_t op_id, const Req& req,
                            const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        if (!detail::expects_edit_receipt<Req>(op_id)) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        openxml_edit_receipt_t receipt{};
        ErrorHandle err;
        const auto rc = openxml_session_cmd_exec(ptr_, fence.raw(), op_id, &req, &receipt, err.out(),
                                                 cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return receipt;
    }

    [[nodiscard]] auto exec(const HostFence& fence, const openxml_sheet_matrix_write_req_t& req,
                            const CancelToken* cancel = nullptr) -> Result<openxml_matrix_write_receipt_t> {
        auto receipt = init_request<openxml_matrix_write_receipt_t>();
        ErrorHandle err;
        const auto rc = openxml_session_cmd_exec(ptr_, fence.raw(), OPENXML_OP_SHEET_CELLS_WRITE_MATRIX,
                                                 &req, &receipt, err.out(),
                                                 cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return receipt;
    }

    [[nodiscard]] auto package(const HostFence& fence) -> PackageFacade {
        return PackageFacade(detail::ExecTarget::for_session(ptr_, fence));
    }
    [[nodiscard]] auto word(const HostFence& fence) -> WordFacade;
    [[nodiscard]] auto sheet(const HostFence& fence) -> SheetFacade;
    [[nodiscard]] auto deck(const HostFence& fence) -> DeckFacade;

    [[nodiscard]] auto publish_patch(const HostFence& fence, openxml_live_apply_fn apply_fn = nullptr,
                                     void* apply_context = nullptr, const CancelToken* cancel = nullptr)
        -> Result<LivePatchResult> {
        LivePatchResult res{};
        openxml_live_patch_info_init(&res.info);
        openxml_blob_lease_t* payload_raw = nullptr;
        openxml_result_t* intent_raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_session_publish_patch(
            ptr_, fence.raw(), apply_fn, apply_context, &res.info,
            &payload_raw, &intent_raw, err.out(),
            cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) {
            if (payload_raw) openxml_blob_release(payload_raw);
            if (intent_raw) openxml_result_release(intent_raw);
            return std::unexpected(Error::from_handle(rc, err));
        }
        if (payload_raw) res.payload.reset(payload_raw, env_anchor_);
        if (intent_raw) res.intent.reset(intent_raw, env_anchor_);
        return res;
    }

private:
    detail::EnvRef env_anchor_;
    openxml_session_t* ptr_ = nullptr;
};

} // namespace openxml::fluent
