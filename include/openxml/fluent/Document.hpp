/// @file Document.hpp
/// @brief Document, ReadView, Transaction, Stage, and PackageFacade for v4 OpenXML::Fluent.
#pragma once

#include <openxml/c/openxml_abi.h>
#include <openxml/c/openxml_render_view.h>
#include <openxml/c/openxml_session.h>
#include <openxml/fluent/Core.hpp>
#include <openxml/fluent/Operations.hpp>
#include <openxml/fluent/Seeds.hpp>

#include <concepts>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace openxml::fluent {

/// @brief Owned result of document validation (differential ECMA-376 check).
struct ValidationReport {
    openxml_validation_report_t summary{};
    std::vector<openxml_validation_issue_t> issues;

    [[nodiscard]] constexpr auto clean() const noexcept -> bool {
        return summary.historical == 0 && summary.current == 0 && summary.introduced == 0;
    }
    [[nodiscard]] constexpr auto no_regressions() const noexcept -> bool {
        return summary.introduced == 0;
    }
};

/// @brief Owned change summary between two document revisions.
struct ChangeSet {
    openxml_change_set_t summary{};
    std::vector<openxml_part_change_t> parts;
};

/// @brief Immutable fixed-revision MVCC read view over a Document.
class ReadView {
public:
    ReadView() noexcept = default;
    explicit ReadView(openxml_view_t* raw, detail::EnvRef env_anchor = {}) noexcept
        : env_anchor_(std::move(env_anchor)), ptr_(raw) {}
    ReadView(const ReadView&) = delete;
    auto operator=(const ReadView&) -> ReadView& = delete;

    ReadView(ReadView&& other) noexcept
        : env_anchor_(std::move(other.env_anchor_)), ptr_(std::exchange(other.ptr_, nullptr)) {}
    auto operator=(ReadView&& other) noexcept -> ReadView& {
        if (this != &other) {
            reset();
            env_anchor_ = std::move(other.env_anchor_);
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    ~ReadView() { reset(); }

    void reset(openxml_view_t* raw = nullptr, detail::EnvRef env_anchor = {}) noexcept {
        if (ptr_) {
            openxml_view_release(ptr_);
        }
        ptr_ = raw;
        env_anchor_ = raw ? std::move(env_anchor) : detail::EnvRef{};
    }

    [[nodiscard]] auto get() const noexcept -> const openxml_view_t* { return ptr_; }
    [[nodiscard]] auto env_anchor() const noexcept -> const detail::EnvRef& { return env_anchor_; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    [[nodiscard]] auto borrow() const -> Result<openxml_borrow_t> {
        openxml_borrow_t token{};
        const auto rc = openxml_view_borrow(ptr_, &token);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return token;
    }

    [[nodiscard]] auto snapshot() const -> Result<std::string> {
        uint64_t required = 0;
        auto rc = openxml_view_snapshot(ptr_, nullptr, 0, &required);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        std::string xml(static_cast<std::size_t>(required), '\0');
        rc = openxml_view_snapshot(ptr_, xml.data(), required, &required);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        xml.resize(static_cast<std::size_t>(required));
        return xml;
    }

    [[nodiscard]] auto part(std::string_view uri, const CancelToken* cancel = nullptr) const -> Result<BlobLease> {
        const auto s = to_str(uri);
        openxml_blob_lease_t* lease = nullptr;
        const auto rc = openxml_view_part(ptr_, &s, &lease, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return BlobLease(lease, env_anchor_);
    }

    [[nodiscard]] auto changes_since(const openxml_borrow_t& base, uint32_t capacity = 64) const -> Result<ChangeSet> {
        ChangeSet cs{};
        cs.parts.resize(capacity);
        const auto rc = openxml_view_changes(ptr_, &base, &cs.summary,
                                             capacity ? cs.parts.data() : nullptr, capacity);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        cs.parts.resize(static_cast<std::size_t>(cs.summary.reported));
        return cs;
    }

    template <detail::QueryRequest Req>
    [[nodiscard]] auto exec(const Req& req) const -> Result<ValueTree> {
        return exec(detail::operation<Req>::id, req);
    }

    template <typename Req>
    [[nodiscard]] auto exec(uint32_t op_id, const Req& req) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        if (!detail::matches_operation<Req>(op_id, detail::CommandKind::query))
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT, op_id));
        const auto rc = openxml_view_exec(ptr_, op_id, &req, &raw, err.out());
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_handle(rc, err, op_id));
        }
        return ValueTree(raw, env_anchor_);
    }

    [[nodiscard]] auto project_sheet_layout(const openxml_sheet_render_query_t& q) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_sheet_layout(ptr_, &q, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }
    [[nodiscard]] auto project_sheet_styles(const openxml_sheet_render_query_t& q) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_sheet_styles(ptr_, &q, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }
    [[nodiscard]] auto project_sheet_values(const openxml_sheet_render_query_t& q) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_sheet_values(ptr_, &q, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }
    [[nodiscard]] auto project_deck_presentation() const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_deck_presentation(ptr_, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }
    [[nodiscard]] auto project_deck_slide(uint32_t slide_index0) const -> Result<ValueTree> {
        auto query = init_request<openxml_deck_render_query_t>();
        query.slide_index0 = slide_index0;
        set_present(query.present_bits, 1);
        return project_deck_slide(query);
    }
    [[nodiscard]] auto project_deck_slide(const openxml_deck_render_query_t& q) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_deck_slide(ptr_, &q, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }
    [[nodiscard]] auto project_word_styles(const openxml_word_render_query_t* q = nullptr) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_word_styles(ptr_, q, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }
    [[nodiscard]] auto project_word_numbering(const openxml_word_render_query_t* q = nullptr) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_word_numbering(ptr_, q, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }
    [[nodiscard]] auto project_word_layout(const openxml_word_render_query_t* q = nullptr) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_word_layout(ptr_, q, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }
    [[nodiscard]] auto project_word_tables(const openxml_word_render_query_t* q = nullptr) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_word_tables(ptr_, q, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }
    [[nodiscard]] auto project_word_text(const openxml_word_render_query_t* q = nullptr) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_word_text(ptr_, q, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }
    [[nodiscard]] auto project_word_fields(const openxml_word_render_query_t* q = nullptr) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_word_fields(ptr_, q, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }
    [[nodiscard]] auto project_word_bookmarks(const openxml_word_render_query_t* q = nullptr) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_word_bookmarks(ptr_, q, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }
    [[nodiscard]] auto project_word_media(const openxml_word_render_query_t* q = nullptr) const -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_project_word_media(ptr_, q, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, env_anchor_);
    }

private:
    detail::EnvRef env_anchor_;
    openxml_view_t* ptr_ = nullptr;
};

/// @brief Staged candidate ready for preview, SHA-256 verification, and atomic finalization.
class Stage {
public:
    Stage() noexcept = default;
    explicit Stage(openxml_stage_t* raw, detail::EnvRef env_anchor = {}) noexcept
        : env_anchor_(std::move(env_anchor)), ptr_(raw) {}
    Stage(const Stage&) = delete;
    auto operator=(const Stage&) -> Stage& = delete;

    Stage(Stage&& other) noexcept
        : env_anchor_(std::move(other.env_anchor_)), ptr_(std::exchange(other.ptr_, nullptr)) {}
    auto operator=(Stage&& other) noexcept -> Stage& {
        if (this != &other) {
            reset();
            env_anchor_ = std::move(other.env_anchor_);
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    ~Stage() { reset(); }

    void reset(openxml_stage_t* raw = nullptr, detail::EnvRef env_anchor = {}) noexcept {
        if (ptr_) {
            openxml_stage_release(ptr_);
        }
        ptr_ = raw;
        env_anchor_ = raw ? std::move(env_anchor) : detail::EnvRef{};
    }

    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    [[nodiscard]] auto preview() const -> Result<BlobLease> {
        openxml_blob_lease_t* lease = nullptr;
        const auto rc = openxml_stage_preview(ptr_, &lease);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return BlobLease(lease, env_anchor_);
    }

    [[nodiscard]] auto sha256() const -> Result<std::string> {
        char buf[65]{};
        const auto rc = openxml_stage_sha256(ptr_, buf, static_cast<uint32_t>(sizeof(buf)));
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return std::string(buf);
    }

    [[nodiscard]] auto finalize_memory() -> Result<std::pair<BlobLease, openxml_publish_receipt_t>> {
        openxml_blob_lease_t* lease = nullptr;
        openxml_publish_receipt_t receipt{};
        const auto rc = openxml_stage_finalize_memory(ptr_, &lease, &receipt);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return std::make_pair(BlobLease(lease, env_anchor_), receipt);
    }

    [[nodiscard]] auto finalize_file(std::string_view utf8_path, std::string_view expected_sha256 = {})
        -> Result<openxml_publish_receipt_t> {
        const auto path_s = to_str(utf8_path);
        const auto sha_s = to_str(expected_sha256);
        openxml_publish_receipt_t receipt{};
        const auto rc = openxml_stage_finalize_file(
            ptr_, &path_s, expected_sha256.empty() ? nullptr : &sha_s, &receipt);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return receipt;
    }

    template <typename Path>
        requires detail::PathArgument<Path>
    [[nodiscard]] auto finalize_file(const Path& path, std::string_view expected_sha256 = {})
        -> Result<openxml_publish_receipt_t> {
        return finalize_file(std::string_view(detail::path_to_utf8(path)), expected_sha256);
    }

    [[nodiscard]] auto finalize_stream(void* context, openxml_stream_write_fn write,
                                       openxml_stream_commit_fn commit, openxml_stream_abort_fn abort)
        -> Result<openxml_publish_receipt_t> {
        openxml_publish_receipt_t receipt{};
        const auto rc = openxml_stage_finalize_stream(ptr_, context, write, commit, abort, &receipt);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return receipt;
    }

private:
    detail::EnvRef env_anchor_;
    openxml_stage_t* ptr_ = nullptr;
};

class HostFence;

namespace detail {

template <typename Req>
[[nodiscard]] constexpr auto expects_edit_receipt(uint32_t op_id) noexcept -> bool {
    return matches_operation<Req>(op_id, CommandKind::edit);
}

/// Document/transaction/session handles are borrowed. Session facades and
/// deferred matrix writes share an immutable, owning snapshot of the fence.
struct ExecTarget {
    openxml_doc_t* doc = nullptr;
    openxml_tx_t* tx = nullptr;
    openxml_session_t* session = nullptr;
    std::shared_ptr<const openxml_host_fence_t> fence;

    [[nodiscard]] static auto for_doc(openxml_doc_t* d, openxml_tx_t* t = nullptr) noexcept -> ExecTarget {
        return {d, t, nullptr, {}};
    }
    [[nodiscard]] static auto for_session(openxml_session_t* s, const HostFence& f) -> ExecTarget;
};

template <typename Req>
[[nodiscard]] inline auto exec_edit(const ExecTarget& target, uint32_t op_id, const Req& req,
                                    const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
    if (!expects_edit_receipt<Req>(op_id)) {
        return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT, op_id));
    }
    openxml_edit_receipt_t receipt{};
    ErrorHandle err;
    const auto rc = target.session
        ? openxml_session_cmd_exec(target.session, target.fence.get(), op_id, &req, &receipt, err.out(),
                                   cancel ? cancel->get() : nullptr)
        : openxml_cmd_exec_cancelable(target.doc, target.tx, op_id, &req, &receipt, err.out(),
                                      cancel ? cancel->get() : nullptr);
    if (rc != OPENXML_OK) {
        return std::unexpected(Error::from_handle(rc, err, op_id));
    }
    return receipt;
}

template <typename Req>
[[nodiscard]] inline auto exec_edit(openxml_doc_t* doc, openxml_tx_t* tx, uint32_t op_id, const Req& req,
                                    const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
    return exec_edit(ExecTarget::for_doc(doc, tx), op_id, req, cancel);
}

[[nodiscard]] inline auto exec_matrix(const ExecTarget& target,
                                      const openxml_sheet_matrix_write_req_t& req,
                                      const CancelToken* cancel = nullptr)
    -> Result<openxml_matrix_write_receipt_t> {
    auto receipt = init_request<openxml_matrix_write_receipt_t>();
    ErrorHandle err;
    const auto rc = target.session
        ? openxml_session_cmd_exec(target.session, target.fence.get(), OPENXML_OP_SHEET_CELLS_WRITE_MATRIX,
                                   &req, &receipt, err.out(), cancel ? cancel->get() : nullptr)
        : openxml_cmd_exec_cancelable(target.doc, target.tx, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX,
                                      &req, &receipt, err.out(), cancel ? cancel->get() : nullptr);
    if (rc != OPENXML_OK) {
        return std::unexpected(Error::from_handle(rc, err, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX));
    }
    return receipt;
}

[[nodiscard]] inline auto exec_matrix(openxml_doc_t* doc, openxml_tx_t* tx,
                                      const openxml_sheet_matrix_write_req_t& req,
                                      const CancelToken* cancel = nullptr)
    -> Result<openxml_matrix_write_receipt_t> {
    return exec_matrix(ExecTarget::for_doc(doc, tx), req, cancel);
}

} // namespace detail

class PackageBatch;
class WordBatch;
class SheetBatch;
class DeckBatch;
class PackageFacade;
class WordFacade;
class SheetFacade;
class DeckFacade;

/// @brief Atomic document transaction; rolls back automatically on destruction unless published or staged.
class Transaction {
public:
    Transaction() noexcept = default;
    Transaction(openxml_doc_t* doc, openxml_tx_t* tx, detail::EnvRef env_anchor = {}) noexcept
        : env_anchor_(std::move(env_anchor)), doc_(doc), tx_(tx) {}
    Transaction(const Transaction&) = delete;
    auto operator=(const Transaction&) -> Transaction& = delete;

    Transaction(Transaction&& other) noexcept
        : env_anchor_(std::move(other.env_anchor_)),
          doc_(std::exchange(other.doc_, nullptr)),
          tx_(std::exchange(other.tx_, nullptr)),
          settled_(std::exchange(other.settled_, true)) {}
    auto operator=(Transaction&& other) noexcept -> Transaction& {
        if (this != &other) {
            reset();
            env_anchor_ = std::move(other.env_anchor_);
            doc_ = std::exchange(other.doc_, nullptr);
            tx_ = std::exchange(other.tx_, nullptr);
            settled_ = std::exchange(other.settled_, true);
        }
        return *this;
    }

    ~Transaction() { reset(); }

    void reset() noexcept {
        if (tx_) {
            if (!settled_) {
                (void)openxml_tx_rollback(tx_);
            }
            openxml_tx_release(tx_);
            tx_ = nullptr;
        }
        doc_ = nullptr;
        settled_ = true;
        env_anchor_.reset();
    }

    [[nodiscard]] auto get() const noexcept -> openxml_tx_t* { return tx_; }
    [[nodiscard]] auto doc() const noexcept -> openxml_doc_t* { return doc_; }
    explicit operator bool() const noexcept { return tx_ != nullptr; }

    [[nodiscard]] auto savepoint() -> Result<uint64_t> {
        uint64_t id = 0;
        const auto rc = openxml_tx_savepoint(tx_, &id);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return id;
    }

    [[nodiscard]] auto rollback_to(uint64_t savepoint_id) -> Status {
        const auto rc = openxml_tx_rollback_to(tx_, savepoint_id);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return {};
    }

    [[nodiscard]] auto write_xml(std::string_view part_uri, std::string_view xml, const CancelToken* cancel = nullptr) -> Status {
        const auto u = to_str(part_uri);
        const auto x = to_str(xml);
        const auto rc = openxml_tx_write_xml(tx_, &u, &x, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return {};
    }

    template <detail::EditRequest Req>
    [[nodiscard]] auto exec(const Req& req, const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return exec(detail::operation<Req>::id, req, cancel);
    }

    template <typename Req>
    [[nodiscard]] auto exec(uint32_t op_id, const Req& req, const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return detail::exec_edit(doc_, tx_, op_id, req, cancel);
    }

    [[nodiscard]] auto exec(const openxml_sheet_matrix_write_req_t& req, const CancelToken* cancel = nullptr)
        -> Result<openxml_matrix_write_receipt_t> {
        return detail::exec_matrix(doc_, tx_, req, cancel);
    }

    [[nodiscard]] auto prepare(const CancelToken* cancel = nullptr) -> Result<uint64_t> {
        uint64_t candidate = 0;
        const auto rc = openxml_tx_prepare(tx_, &candidate, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return candidate;
    }

    [[nodiscard]] auto publish(uint64_t candidate) -> Status {
        const auto rc = openxml_tx_publish(tx_, candidate);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        settled_ = true;
        return {};
    }

    [[nodiscard]] auto commit(const CancelToken* cancel = nullptr) -> Status {
        auto candidate = prepare(cancel);
        if (!candidate) return std::unexpected(candidate.error());
        return publish(*candidate);
    }

    [[nodiscard]] auto rollback() -> Status {
        if (!tx_) return {};
        const auto rc = openxml_tx_rollback(tx_);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        settled_ = true;
        return {};
    }

    [[nodiscard]] auto stage(uint32_t format, const openxml_publish_key_t& key, bool dry_run = false,
                             const CancelToken* cancel = nullptr) -> Result<Stage> {
        openxml_stage_t* raw = nullptr;
        const auto rc = openxml_tx_stage(tx_, format, &key, dry_run ? 1u : 0u,
                                         cancel ? cancel->get() : nullptr, &raw);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        settled_ = true;
        return Stage(raw, env_anchor_);
    }

    [[nodiscard]] auto package() -> PackageFacade;
    [[nodiscard]] auto word() -> WordFacade;
    [[nodiscard]] auto sheet() -> SheetFacade;
    [[nodiscard]] auto deck() -> DeckFacade;

private:
    detail::EnvRef env_anchor_;
    openxml_doc_t* doc_ = nullptr;
    openxml_tx_t* tx_ = nullptr;
    bool settled_ = true;
};

/// @brief Facade for package metadata, part inspection, and shared media resources.
class PackageFacade {
public:
    /// Eager edits, stopping at the first error. Include Batch.hpp or fluent.hpp.
    [[nodiscard]] auto batch() const -> PackageBatch;

    explicit PackageFacade(openxml_doc_t* doc, openxml_tx_t* tx = nullptr) noexcept
        : target_(detail::ExecTarget::for_doc(doc, tx)) {}
    explicit PackageFacade(detail::ExecTarget target) noexcept : target_(std::move(target)) {}

    [[nodiscard]] auto raw_doc() const noexcept -> openxml_doc_t* { return target_.doc; }
    [[nodiscard]] auto raw_tx() const noexcept -> openxml_tx_t* { return target_.tx; }
    [[nodiscard]] auto raw_session() const noexcept -> openxml_session_t* { return target_.session; }

    /// @brief Low-level escape hatch for invoking any C ABI package/document command on this target.
    template <detail::EditRequest Req>
    [[nodiscard]] auto exec(const Req& req, const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return exec(detail::operation<Req>::id, req, cancel);
    }

    template <typename Req>
    [[nodiscard]] auto exec(uint32_t op_id, const Req& req, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        return detail::exec_edit(target_, op_id, req, cancel);
    }

    [[nodiscard]] auto set_core_properties(std::string_view title = {}, std::string_view subject = {},
                                           std::string_view creator = {}, std::string_view keywords = {},
                                           std::string_view description = {}, std::string_view category = {},
                                           std::string_view revision = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_package_set_core_properties_t>();
        if (!title.empty()) { req.title = to_str(title); set_present(req.present_bits, 0); }
        if (!subject.empty()) { req.subject = to_str(subject); set_present(req.present_bits, 1); }
        if (!creator.empty()) { req.creator = to_str(creator); set_present(req.present_bits, 2); }
        if (!keywords.empty()) { req.keywords = to_str(keywords); set_present(req.present_bits, 3); }
        if (!description.empty()) { req.description = to_str(description); set_present(req.present_bits, 4); }
        if (!category.empty()) { req.category = to_str(category); set_present(req.present_bits, 5); }
        if (!revision.empty()) { req.revision = to_str(revision); set_present(req.present_bits, 6); }
        return detail::exec_edit(target_, OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, req, cancel);
    }

    [[nodiscard]] auto remove_personal_info(std::string_view anonymized_author = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_package_remove_personal_info_t>();
        if (!anonymized_author.empty()) {
            req.anonymized_author = to_str(anonymized_author);
            set_present(req.present_bits, 0);
        }
        return detail::exec_edit(target_, OPENXML_OP_PACKAGE_METADATA_REMOVE_PERSONAL_INFO, req, cancel);
    }

    [[nodiscard]] auto remove_comments(const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        const auto req = init_request<openxml_cmd_package_remove_comments_t>();
        return detail::exec_edit(target_, OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS, req, cancel);
    }

    [[nodiscard]] auto scan_placeholders(const ReadView& view, std::string_view open_delim = {},
                                         std::string_view close_delim = {}) const -> Result<ValueTree> {
        auto req = init_request<openxml_cmd_package_scan_placeholders_t>();
        if (!open_delim.empty()) { req.open_delimiter = to_str(open_delim); set_present(req.present_bits, 0); }
        if (!close_delim.empty()) { req.close_delimiter = to_str(close_delim); set_present(req.present_bits, 1); }
        return view.exec(OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS, req);
    }

    [[nodiscard]] auto get_core_properties(const ReadView& view) const -> Result<ValueTree> {
        const auto req = init_request<openxml_cmd_package_get_core_properties_t>();
        return view.exec(OPENXML_OP_PACKAGE_METADATA_GET_CORE_PROPERTIES, req);
    }

    [[nodiscard]] auto list_parts(const ReadView& view, std::string_view prefix = {},
                                  std::string_view content_type_contains = {}) const -> Result<ValueTree> {
        auto req = init_request<openxml_cmd_package_list_parts_t>();
        if (!prefix.empty()) { req.prefix = to_str(prefix); set_present(req.present_bits, 0); }
        if (!content_type_contains.empty()) {
            req.content_type_contains = to_str(content_type_contains);
            set_present(req.present_bits, 1);
        }
        return view.exec(OPENXML_OP_PACKAGE_INSPECT_LIST_PARTS, req);
    }

    [[nodiscard]] auto read_part_xml(const ReadView& view, std::string_view part_uri,
                                     uint64_t max_bytes = 0) const -> Result<ValueTree> {
        auto req = init_request<openxml_cmd_package_read_part_xml_t>();
        req.part_uri = to_str(part_uri);
        if (max_bytes) { req.max_bytes = max_bytes; set_present(req.present_bits, 0); }
        return view.exec(OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, req);
    }

    [[nodiscard]] auto write_part_xml(std::string_view part_uri, std::string_view xml,
                                      std::string_view expected_sha256 = {}, bool allow_opc_metadata = false,
                                      bool validate = true, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_package_write_part_xml_t>();
        req.part_uri = to_str(part_uri);
        req.xml = to_str(xml);
        if (!expected_sha256.empty()) {
            req.expected_sha256 = to_str(expected_sha256);
            set_present(req.present_bits, 0);
        }
        req.allow_opc_metadata = tribool_u8(allow_opc_metadata);
        set_present(req.present_bits, 1);
        req.validate = tribool_u8(validate);
        set_present(req.present_bits, 2);
        return detail::exec_edit(target_, OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML, req, cancel);
    }

    [[nodiscard]] auto add_image_resource(std::span<const uint8_t> data, std::string_view mime_type = {},
                                          std::string_view name = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_package_add_image_resource_t>();
        req.data = make_slice(data.data(), data.size());
        set_present(req.present_bits, 0);
        if (!mime_type.empty()) { req.mime_type = to_str(mime_type); set_present(req.present_bits, 2); }
        if (!name.empty()) { req.name = to_str(name); set_present(req.present_bits, 3); }
        return detail::exec_edit(target_, OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, req, cancel);
    }

    [[nodiscard]] auto add_image_resource_from_file(std::string_view utf8_path, std::string_view mime_type = {},
                                                    std::string_view name = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_package_add_image_resource_t>();
        req.path = to_str(utf8_path);
        set_present(req.present_bits, 1);
        if (!mime_type.empty()) { req.mime_type = to_str(mime_type); set_present(req.present_bits, 2); }
        if (!name.empty()) { req.name = to_str(name); set_present(req.present_bits, 3); }
        return detail::exec_edit(target_, OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, req, cancel);
    }

    template <typename Path>
        requires detail::PathArgument<Path>
    [[nodiscard]] auto add_image_resource_from_file(const Path& path, std::string_view mime_type = {},
                                                    std::string_view name = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        const auto utf8 = detail::path_to_utf8(path);
        return add_image_resource_from_file(std::string_view(utf8), mime_type, name, cancel);
    }

private:
    detail::ExecTarget target_;
};

inline auto Transaction::package() -> PackageFacade {
    return PackageFacade(doc_, tx_);
}

namespace detail {
template <typename Tx, typename Fn>
[[nodiscard]] auto invoke_transaction(Tx& tx, Fn&& fn) -> Status {
    using Return = std::invoke_result_t<Fn&&, Tx&>;
    if constexpr (std::is_void_v<Return>) {
        std::invoke(std::forward<Fn>(fn), tx);
        return {};
    } else {
        static_assert(std::same_as<Return, Status>, "transaction callback must return void or Status");
        return std::invoke(std::forward<Fn>(fn), tx);
    }
}
} // namespace detail

/// @brief Owning RAII handle over openxml_doc_t* (move-only, double-release safe).
class Document {
public:
    Document() noexcept = default;
    explicit Document(openxml_doc_t* raw, detail::EnvRef env_anchor = {}) noexcept
        : env_anchor_(std::move(env_anchor)), ptr_(raw) {}
    Document(const Document&) = delete;
    auto operator=(const Document&) -> Document& = delete;

    Document(Document&& other) noexcept
        : env_anchor_(std::move(other.env_anchor_)), ptr_(std::exchange(other.ptr_, nullptr)) {}
    auto operator=(Document&& other) noexcept -> Document& {
        if (this != &other) {
            reset();
            env_anchor_ = std::move(other.env_anchor_);
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    ~Document() { reset(); }

    void reset(openxml_doc_t* raw = nullptr, detail::EnvRef env_anchor = {}) noexcept {
        if (ptr_) {
            openxml_doc_release(ptr_);
        }
        ptr_ = raw;
        env_anchor_ = raw ? std::move(env_anchor) : detail::EnvRef{};
    }

    [[nodiscard]] auto get() const noexcept -> openxml_doc_t* { return ptr_; }
    [[nodiscard]] auto env_anchor() const noexcept -> const detail::EnvRef& { return env_anchor_; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    [[nodiscard]] auto state() const -> Result<std::pair<uint32_t, uint64_t>> {
        uint32_t st = 0;
        uint64_t rev = 0;
        const auto rc = openxml_doc_state(ptr_, &st, &rev);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return std::make_pair(st, rev);
    }

    [[nodiscard]] auto revision() const -> Result<uint64_t> {
        auto st = state();
        if (!st) return std::unexpected(st.error());
        return st->second;
    }

    [[nodiscard]] auto info() const -> Result<openxml_doc_info_t> {
        auto out = init_request<openxml_doc_info_t>();
        const auto rc = openxml_doc_info(ptr_, &out);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return out;
    }

    [[nodiscard]] auto borrow() const -> Result<openxml_borrow_t> {
        openxml_borrow_t token{};
        const auto rc = openxml_doc_borrow(ptr_, &token);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return token;
    }

    [[nodiscard]] auto check(const openxml_borrow_t& token) const -> Status {
        const auto rc = openxml_doc_check(ptr_, &token);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return {};
    }

    [[nodiscard]] auto restrict_writes() -> Status {
        const auto rc = openxml_doc_restrict_writes(ptr_);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return {};
    }

    [[nodiscard]] auto validate(const Transaction* tx = nullptr, uint32_t issue_capacity = 64,
                                const CancelToken* cancel = nullptr) const -> Result<ValidationReport> {
        ValidationReport rep{};
        rep.issues.resize(issue_capacity);
        const auto rc = openxml_doc_validate(
            ptr_, tx ? tx->get() : nullptr, &rep.summary,
            issue_capacity ? rep.issues.data() : nullptr, issue_capacity,
            cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        rep.issues.resize(static_cast<std::size_t>(rep.summary.reported));
        return rep;
    }

    [[nodiscard]] auto acquire_view() const -> Result<ReadView> {
        openxml_view_t* v = nullptr;
        const auto rc = openxml_view_acquire(ptr_, &v);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return ReadView(v, env_anchor_);
    }

    [[nodiscard]] auto view_pins() const -> Result<openxml_view_pins_t> {
        openxml_view_pins_t pins{};
        const auto rc = openxml_doc_view_pins(ptr_, &pins);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return pins;
    }

    [[nodiscard]] auto begin_tx(const openxml_borrow_t* expected = nullptr) -> Result<Transaction> {
        openxml_tx_t* tx = nullptr;
        const auto rc = openxml_tx_begin(ptr_, expected, &tx);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return Transaction(ptr_, tx, env_anchor_);
    }

    template <detail::EditRequest Req>
    [[nodiscard]] auto exec(const Req& req, const Transaction* tx = nullptr,
                            const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return exec(detail::operation<Req>::id, req, tx, cancel);
    }

    template <typename Req>
    [[nodiscard]] auto exec(uint32_t op_id, const Req& req, const Transaction* tx = nullptr,
                            const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return detail::exec_edit(ptr_, tx ? tx->get() : nullptr, op_id, req, cancel);
    }

    [[nodiscard]] auto exec(const openxml_sheet_matrix_write_req_t& req, const Transaction* tx = nullptr,
                            const CancelToken* cancel = nullptr) -> Result<openxml_matrix_write_receipt_t> {
        return detail::exec_matrix(ptr_, tx ? tx->get() : nullptr, req, cancel);
    }

    [[nodiscard]] auto save_zip(const CancelToken* cancel = nullptr) const -> Result<BlobLease> {
        openxml_blob_lease_t* lease = nullptr;
        const auto rc = openxml_doc_save_zip(ptr_, &lease, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return BlobLease(lease, env_anchor_);
    }

    [[nodiscard]] auto save_zip_file(std::string_view utf8_path, const CancelToken* cancel = nullptr) const -> Status {
        auto lease = save_zip(cancel);
        if (!lease) return std::unexpected(lease.error());
        return detail::write_file_bytes(utf8_path, lease->bytes());
    }

    template <typename Path>
        requires detail::PathArgument<Path>
    [[nodiscard]] auto save_zip_file(const Path& path, const CancelToken* cancel = nullptr) const -> Status {
        return save_zip_file(std::string_view(detail::path_to_utf8(path)), cancel);
    }

    [[nodiscard]] auto save(std::string_view utf8_path, const CancelToken* cancel = nullptr) const -> Status {
        return save_zip_file(utf8_path, cancel);
    }

    template <typename Path>
        requires detail::PathArgument<Path>
    [[nodiscard]] auto save(const Path& path, const CancelToken* cancel = nullptr) const -> Status {
        return save_zip_file(std::string_view(detail::path_to_utf8(path)), cancel);
    }

    /// @brief Execute a callback inside an atomic transaction; commits on success, rolls back on error.
    template <typename Fn>
    [[nodiscard]] auto transact(Fn&& fn, const openxml_borrow_t* expected = nullptr, const CancelToken* cancel = nullptr)
        -> Status {
        static_assert(std::same_as<std::invoke_result_t<Fn&&, Transaction&>, Status>,
                      "Return Status from the transaction callback, e.g. return batch.finish()");
        auto tx = begin_tx(expected);
        if (!tx) return std::unexpected(tx.error());
        if (auto status = std::invoke(std::forward<Fn>(fn), *tx); !status) return status;
        return tx->commit(cancel);
    }

    [[nodiscard]] auto save_flat(const CancelToken* cancel = nullptr) const -> Result<BlobLease> {
        openxml_blob_lease_t* lease = nullptr;
        const auto rc = openxml_doc_save_flat(ptr_, &lease, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return BlobLease(lease, env_anchor_);
    }

    [[nodiscard]] auto part(std::string_view uri, const CancelToken* cancel = nullptr) const -> Result<BlobLease> {
        const auto u = to_str(uri);
        openxml_blob_lease_t* lease = nullptr;
        const auto rc = openxml_doc_part(ptr_, &u, &lease, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return BlobLease(lease, env_anchor_);
    }

    [[nodiscard]] auto snapshot() const -> Result<std::string> {
        uint64_t required = 0;
        auto rc = openxml_doc_snapshot(ptr_, nullptr, 0, &required);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        std::string xml(static_cast<std::size_t>(required), '\0');
        rc = openxml_doc_snapshot(ptr_, xml.data(), required, &required);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        xml.resize(static_cast<std::size_t>(required));
        return xml;
    }

    [[nodiscard]] auto replay() const -> Result<Document> {
        openxml_doc_t* out = nullptr;
        const auto rc = openxml_doc_replay(ptr_, &out);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return Document(out, env_anchor_);
    }

    [[nodiscard]] auto package(Transaction* tx = nullptr) -> PackageFacade {
        return PackageFacade(ptr_, tx ? tx->get() : nullptr);
    }
    [[nodiscard]] auto word(Transaction* tx = nullptr) -> WordFacade;
    [[nodiscard]] auto sheet(Transaction* tx = nullptr) -> SheetFacade;
    [[nodiscard]] auto deck(Transaction* tx = nullptr) -> DeckFacade;

private:
    detail::EnvRef env_anchor_;
    openxml_doc_t* ptr_ = nullptr;
};

inline auto Env::create_document() const -> Result<Document> {
    openxml_doc_t* p = nullptr;
    const auto rc = openxml_doc_create(get(), &p);
    if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
    return Document(p, anchor_);
}

inline auto Env::create_word(const CancelToken* cancel) const -> Result<Document> {
    const auto zip = seeds::minimal_docx();
    return open_zip(zip, cancel);
}

inline auto Env::create_sheet(std::string_view initial_sheet_name, const CancelToken* cancel) const
    -> Result<Document> {
    const auto zip = seeds::minimal_xlsx(initial_sheet_name);
    if (zip.empty()) return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
    return open_zip(zip, cancel);
}

inline auto Env::create_deck(int64_t width_emu, int64_t height_emu, const CancelToken* cancel) const
    -> Result<Document> {
    const auto zip = seeds::minimal_pptx(width_emu, height_emu);
    if (zip.empty()) return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
    return open_zip(zip, cancel);
}

inline auto Env::open(std::string_view utf8_path, const CancelToken* cancel) const -> Result<Document> {
    return open_zip_file(utf8_path, cancel);
}

template <typename Path>
    requires detail::PathArgument<Path>
inline auto Env::open(const Path& path, const CancelToken* cancel) const -> Result<Document> {
    return open_zip_file(std::string_view(detail::path_to_utf8(path)), cancel);
}

template <typename Path>
    requires detail::PathArgument<Path>
inline auto Env::open_zip_file(const Path& path, const CancelToken* cancel) const
    -> Result<Document> {
    return open_zip_file(std::string_view(detail::path_to_utf8(path)), cancel);
}

inline auto Env::open_zip(std::span<const uint8_t> bytes, const CancelToken* cancel) const -> Result<Document> {
    openxml_doc_t* p = nullptr;
    const auto rc = openxml_doc_open_zip(get(), bytes.data(), static_cast<uint64_t>(bytes.size()),
                                         cancel ? cancel->get() : nullptr, &p);
    if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
    return Document(p, anchor_);
}

inline auto Env::open_zip_ex(std::span<const uint8_t> bytes, const openxml_open_options_t& options,
                             const CancelToken* cancel) const -> Result<Document> {
    openxml_doc_t* p = nullptr;
    const auto rc = openxml_doc_open_zip_ex(get(), bytes.data(), static_cast<uint64_t>(bytes.size()),
                                            &options, cancel ? cancel->get() : nullptr, &p);
    if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
    return Document(p, anchor_);
}

inline auto Env::open_zip_file(std::string_view utf8_path, const CancelToken* cancel) const -> Result<Document> {
    auto bytes = detail::read_file_bytes(utf8_path);
    if (!bytes) return std::unexpected(bytes.error());
    return open_zip(*bytes, cancel);
}

inline auto Env::open_flat(std::string_view flat_xml, uint32_t session, const CancelToken* cancel) const
    -> Result<Document> {
    openxml_doc_t* p = nullptr;
    const auto rc = openxml_doc_open_flat(get(), flat_xml.data(), static_cast<uint64_t>(flat_xml.size()),
                                          session, cancel ? cancel->get() : nullptr, &p);
    if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
    return Document(p, anchor_);
}

} // namespace openxml::fluent
