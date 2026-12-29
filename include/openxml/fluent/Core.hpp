/// @file Core.hpp
/// @brief Core RAII handles, flat node-pool builder, and Environment for v4 OpenXML::Fluent.
#pragma once

#include <openxml/c/openxml_abi.h>
#include <openxml/fluent/Error.hpp>

#include <atomic>
#include <cerrno>
#include <chrono>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

namespace openxml::fluent {

namespace detail {

/// @brief Shared environment lifetime anchor ensuring child handles outlive their Env wrapper safely.
struct EnvAnchor {
    std::atomic_size_t refs{1};
    openxml_env_t* raw = nullptr;
    explicit EnvAnchor(openxml_env_t* p) noexcept : raw(p) {}
    EnvAnchor(const EnvAnchor&) = delete;
    auto operator=(const EnvAnchor&) -> EnvAnchor& = delete;
    ~EnvAnchor() {
        if (raw) {
            (void)openxml_env_destroy(raw);
            raw = nullptr;
        }
    }
    auto destroy_explicit() noexcept -> int32_t {
        if (!raw) return OPENXML_OK;
        const auto rc = openxml_env_destroy(raw);
        if (rc == OPENXML_OK) raw = nullptr;
        return rc;
    }
};

// The refcount lives in the same nothrow allocation as the handle.
class EnvRef {
    EnvAnchor* anchor_{};
public:
    EnvRef() noexcept = default;
    explicit EnvRef(EnvAnchor* anchor) noexcept : anchor_(anchor) {}
    EnvRef(const EnvRef& other) noexcept : anchor_(other.anchor_) {
        if (anchor_) anchor_->refs.fetch_add(1, std::memory_order_relaxed);
    }
    EnvRef(EnvRef&& other) noexcept : anchor_(std::exchange(other.anchor_, nullptr)) {}
    auto operator=(EnvRef other) noexcept -> EnvRef& {
        std::swap(anchor_, other.anchor_);
        return *this;
    }
    ~EnvRef() { reset(); }
    void reset() noexcept {
        auto* p = std::exchange(anchor_, nullptr);
        if (p && p->refs.fetch_sub(1, std::memory_order_acq_rel) == 1) delete p;
    }
    [[nodiscard]] explicit operator bool() const noexcept { return anchor_ != nullptr; }
    [[nodiscard]] auto operator->() const noexcept -> EnvAnchor* { return anchor_; }
};

} // namespace detail

/// @brief Memory accounting snapshot for one openxml_env_t budget lane.
struct BudgetStats {
    uint64_t used = 0;
    uint64_t limit = 0;
};

/// @brief Move-only, null-safe, double-release-safe lease over immutable engine bytes.
class BlobLease {
public:
    BlobLease() noexcept = default;
    explicit BlobLease(openxml_blob_lease_t* raw, detail::EnvRef env_anchor = {}) noexcept
        : env_anchor_(std::move(env_anchor)), ptr_(raw) {}
    BlobLease(const BlobLease&) = delete;
    auto operator=(const BlobLease&) -> BlobLease& = delete;

    BlobLease(BlobLease&& other) noexcept
        : env_anchor_(std::move(other.env_anchor_)), ptr_(std::exchange(other.ptr_, nullptr)) {}
    auto operator=(BlobLease&& other) noexcept -> BlobLease& {
        if (this != &other) {
            reset();
            env_anchor_ = std::move(other.env_anchor_);
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    ~BlobLease() { reset(); }

    void reset(openxml_blob_lease_t* raw = nullptr, detail::EnvRef env_anchor = {}) noexcept {
        if (ptr_) {
            openxml_blob_release(ptr_);
        }
        ptr_ = raw;
        env_anchor_ = raw ? std::move(env_anchor) : detail::EnvRef{};
    }

    [[nodiscard]] auto get() const noexcept -> const openxml_blob_lease_t* { return ptr_; }
    [[nodiscard]] auto out() noexcept -> openxml_blob_lease_t** {
        reset();
        return &ptr_;
    }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    auto bytes() const && noexcept -> std::span<const uint8_t> = delete;
    [[nodiscard]] auto bytes() const & noexcept -> std::span<const uint8_t> {
        if (!ptr_) {
            return {};
        }
        const void* data = nullptr;
        uint64_t size = 0;
        if (openxml_blob_data(ptr_, &data, &size) != OPENXML_OK || !data || !size) {
            return {};
        }
        return {static_cast<const uint8_t*>(data), static_cast<std::size_t>(size)};
    }

    auto as_string_view() const && noexcept -> std::string_view = delete;
    [[nodiscard]] auto as_string_view() const & noexcept -> std::string_view {
        const auto b = bytes();
        return {reinterpret_cast<const char*>(b.data()), b.size()};
    }

    [[nodiscard]] auto to_vector() const -> std::vector<uint8_t> {
        const auto b = bytes();
        return {b.begin(), b.end()};
    }

    [[nodiscard]] auto to_string() const -> std::string {
        const auto sv = as_string_view();
        return std::string(sv);
    }

private:
    detail::EnvRef env_anchor_;
    openxml_blob_lease_t* ptr_ = nullptr;
};

/// @brief Move-only cooperative cancellation token bound to an Environment.
class CancelToken {
public:
    CancelToken() noexcept = default;
    explicit CancelToken(openxml_cancel_t* raw, detail::EnvRef env_anchor = {}) noexcept
        : env_anchor_(std::move(env_anchor)), ptr_(raw) {}
    CancelToken(const CancelToken&) = delete;
    auto operator=(const CancelToken&) -> CancelToken& = delete;

    CancelToken(CancelToken&& other) noexcept
        : env_anchor_(std::move(other.env_anchor_)), ptr_(std::exchange(other.ptr_, nullptr)) {}
    auto operator=(CancelToken&& other) noexcept -> CancelToken& {
        if (this != &other) {
            reset();
            env_anchor_ = std::move(other.env_anchor_);
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    ~CancelToken() { reset(); }

    void reset(openxml_cancel_t* raw = nullptr, detail::EnvRef env_anchor = {}) noexcept {
        if (ptr_) {
            openxml_cancel_release(ptr_);
        }
        ptr_ = raw;
        env_anchor_ = raw ? std::move(env_anchor) : detail::EnvRef{};
    }

    [[nodiscard]] auto get() const noexcept -> const openxml_cancel_t* { return ptr_; }
    [[nodiscard]] auto raw() noexcept -> openxml_cancel_t* { return ptr_; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    [[nodiscard]] auto cancel() noexcept -> Status {
        if (!ptr_) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        const auto rc = openxml_cancel_request(ptr_);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return {};
    }

    [[nodiscard]] auto is_cancelled() const noexcept -> bool {
        return ptr_ && openxml_cancel_poll(ptr_) != 0;
    }

private:
    detail::EnvRef env_anchor_;
    openxml_cancel_t* ptr_ = nullptr;
};

namespace detail {
[[nodiscard]] constexpr auto pool_slice(std::string_view pool, uint32_t offset, uint32_t size) noexcept
    -> std::string_view {
    if (!size || offset > pool.size() || size > pool.size() - offset) return {};
    return pool.substr(offset, size);
}
} // namespace detail

class ValueTree;

/// @brief Borrowed node. Keep the owning ValueTree alive and stationary until
/// the node, its descendants, and any strings borrowed from them are no longer used.
struct ValueNodeView {
    const openxml_value_node_t* node = nullptr;
    std::string_view utf8_pool{};
    const ValueTree* owner = nullptr;
    uint32_t index = UINT32_MAX;

    [[nodiscard]] constexpr auto valid() const noexcept -> bool { return node != nullptr; }
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return node != nullptr; }
    [[nodiscard]] constexpr auto kind() const noexcept -> uint8_t {
        return node ? node->kind : static_cast<uint8_t>(OPENXML_VALUE_KIND_NIL);
    }
    [[nodiscard]] constexpr auto is_object() const noexcept -> bool { return valid() && kind() == OPENXML_VALUE_KIND_OBJECT; }
    [[nodiscard]] constexpr auto is_array() const noexcept -> bool { return valid() && kind() == OPENXML_VALUE_KIND_ARRAY; }
    [[nodiscard]] constexpr auto is_text() const noexcept -> bool { return valid() && kind() == OPENXML_VALUE_KIND_TEXT; }
    [[nodiscard]] constexpr auto is_integer() const noexcept -> bool { return valid() && kind() == OPENXML_VALUE_KIND_INTEGER; }
    [[nodiscard]] constexpr auto is_number() const noexcept -> bool { return valid() && kind() == OPENXML_VALUE_KIND_NUMBER; }
    [[nodiscard]] constexpr auto is_bool() const noexcept -> bool { return valid() && kind() == OPENXML_VALUE_KIND_BOOL; }
    [[nodiscard]] constexpr auto is_null() const noexcept -> bool { return !valid() || kind() == OPENXML_VALUE_KIND_NIL; }
    [[nodiscard]] constexpr auto key() const noexcept -> std::string_view {
        return node ? detail::pool_slice(utf8_pool, node->key_offset, node->key_len) : std::string_view{};
    }
    [[nodiscard]] constexpr auto text() const noexcept -> std::string_view {
        return node ? detail::pool_slice(utf8_pool, node->text_offset, node->text_len) : std::string_view{};
    }
    [[nodiscard]] constexpr auto integer() const noexcept -> int64_t {
        return node ? node->integer_value : 0;
    }
    [[nodiscard]] constexpr auto number() const noexcept -> double {
        return node ? node->number_value : 0.0;
    }
    /// Prefer try_double() when a missing or non-numeric cell must differ from zero.
    [[nodiscard]] constexpr auto try_double() const noexcept -> std::optional<double> {
        if (is_integer()) return static_cast<double>(integer());
        if (is_number()) return number();
        return std::nullopt;
    }
    [[nodiscard]] constexpr auto try_integer() const noexcept -> std::optional<int64_t> {
        return is_integer() ? std::optional<int64_t>(integer()) : std::nullopt;
    }
    [[nodiscard]] constexpr auto try_bool() const noexcept -> std::optional<bool> {
        return is_bool() ? std::optional<bool>(node->integer_value != 0) : std::nullopt;
    }
    [[nodiscard]] constexpr auto try_text() const noexcept -> std::optional<std::string_view> {
        return is_text() ? std::optional<std::string_view>(text()) : std::nullopt;
    }
    [[nodiscard]] constexpr auto double_or(double fallback) const noexcept -> double {
        return try_double().value_or(fallback);
    }
    [[nodiscard]] auto require_double() const -> Result<double> {
        if (const auto value = try_double()) return *value;
        return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
    }
    [[nodiscard]] constexpr auto as_double() const noexcept -> double {
        if (!node) return 0.0;
        if (node->kind == OPENXML_VALUE_KIND_INTEGER) return static_cast<double>(node->integer_value);
        return node->number_value;
    }
    [[nodiscard]] constexpr auto boolean() const noexcept -> bool {
        return node && node->integer_value != 0;
    }

    [[nodiscard]] inline auto child(std::string_view child_key) const noexcept -> ValueNodeView;
    [[nodiscard]] inline auto operator[](std::string_view child_key) const noexcept -> ValueNodeView {
        return child(child_key);
    }
    [[nodiscard]] inline auto at(std::size_t child_pos) const noexcept -> ValueNodeView;
    [[nodiscard]] inline auto operator[](std::size_t child_pos) const noexcept -> ValueNodeView {
        return at(child_pos);
    }
    [[nodiscard]] inline auto child_count() const noexcept -> std::size_t;
    [[nodiscard]] inline auto children() const -> std::vector<ValueNodeView>;
};

/// @brief Owning Class C result wrapper (value tree or typed RenderView projections).
class ValueTree {
public:
    ValueTree() noexcept = default;
    explicit ValueTree(openxml_result_t* raw, detail::EnvRef env_anchor = {}) noexcept
        : env_anchor_(std::move(env_anchor)), ptr_(raw) {}
    ValueTree(const ValueTree&) = delete;
    auto operator=(const ValueTree&) -> ValueTree& = delete;

    ValueTree(ValueTree&& other) noexcept
        : env_anchor_(std::move(other.env_anchor_)),
          ptr_(std::exchange(other.ptr_, nullptr)),
          local_(std::move(other.local_)),
          child_index_(other.child_index_.exchange(nullptr, std::memory_order_acq_rel)) {}
    auto operator=(ValueTree&& other) noexcept -> ValueTree& {
        if (this != &other) {
            reset();
            env_anchor_ = std::move(other.env_anchor_);
            ptr_ = std::exchange(other.ptr_, nullptr);
            local_ = std::move(other.local_);
            child_index_.store(other.child_index_.exchange(nullptr, std::memory_order_acq_rel),
                               std::memory_order_release);
        }
        return *this;
    }

    ~ValueTree() { reset(); }

    void reset(openxml_result_t* raw = nullptr, detail::EnvRef env_anchor = {}) noexcept {
        delete child_index_.exchange(nullptr, std::memory_order_acq_rel);
        local_.reset();
        if (ptr_) {
            openxml_result_release(ptr_);
        }
        ptr_ = raw;
        env_anchor_ = raw ? std::move(env_anchor) : detail::EnvRef{};
    }

    [[nodiscard]] auto get() const noexcept -> const openxml_result_t* { return ptr_; }
    [[nodiscard]] auto out() noexcept -> openxml_result_t** {
        reset();
        return &ptr_;
    }
    explicit operator bool() const noexcept { return ptr_ != nullptr || local_ != nullptr; }

    auto as_value() const && noexcept -> const openxml_result_view_t* = delete;
    [[nodiscard]] auto as_value() const & noexcept -> const openxml_result_view_t* {
        if (local_) return &local_->view;
        return ptr_ ? openxml_result_as_value(ptr_) : nullptr;
    }

    [[nodiscard]] auto revision() const noexcept -> uint64_t {
        const auto* v = as_value();
        return v ? v->revision : 0;
    }

    [[nodiscard]] auto node_count() const noexcept -> std::size_t {
        const auto* v = as_value();
        return v ? static_cast<std::size_t>(v->nodes.len) : 0;
    }

    auto pool() const && noexcept -> std::string_view = delete;
    [[nodiscard]] auto pool() const & noexcept -> std::string_view {
        const auto* v = as_value();
        return v ? to_sv(v->utf8_pool) : std::string_view{};
    }

    auto node_at(std::size_t index) const && noexcept -> ValueNodeView = delete;
    [[nodiscard]] auto node_at(std::size_t index) const & noexcept -> ValueNodeView {
        const auto* v = as_value();
        if (!readable(v) || index >= v->nodes.len) return {};
        return at(*v, static_cast<uint32_t>(index));
    }

    auto root() const && noexcept -> ValueNodeView = delete;
    [[nodiscard]] auto root() const & noexcept -> ValueNodeView { return node_at(0); }

    auto operator[](std::string_view key) const && noexcept -> ValueNodeView = delete;
    [[nodiscard]] auto operator[](std::string_view key) const & noexcept -> ValueNodeView {
        return find_child(0, key);
    }

    [[nodiscard]] auto child_count(uint32_t parent) const noexcept -> std::size_t {
        std::size_t count = 0;
        visit_children(parent, [&](ValueNodeView) { ++count; return true; });
        return count;
    }

    auto nth_child(uint32_t parent, std::size_t pos) const && noexcept -> ValueNodeView = delete;
    [[nodiscard]] auto nth_child(uint32_t parent, std::size_t pos) const & noexcept -> ValueNodeView {
        ValueNodeView result;
        visit_children(parent, [&](ValueNodeView child) {
            if (pos != 0) { --pos; return true; }
            result = child;
            return false;
        });
        return result;
    }

    auto children(uint32_t parent) const && -> std::vector<ValueNodeView> = delete;
    [[nodiscard]] auto children(uint32_t parent) const & -> std::vector<ValueNodeView> {
        std::vector<ValueNodeView> out;
        visit_children(parent, [&](ValueNodeView child) { out.push_back(child); return true; });
        return out;
    }

    auto find_child(uint32_t parent, std::string_view key) const && noexcept -> ValueNodeView = delete;
    [[nodiscard]] auto find_child(uint32_t parent, std::string_view key) const & noexcept -> ValueNodeView {
        const auto* v = as_value();
        if (!readable(v) || parent >= v->nodes.len) return {};
        if (const auto* idx = index_for(*v)) {
            auto slot = static_cast<uint32_t>(hash_parent_key(parent, key)) & idx->mask;
            while (const auto i = idx->buckets[slot]) {
                auto child = at(*v, i);
                if (child.node->parent_idx == parent && child.key() == key) return child;
                slot = (slot + 1u) & idx->mask;
            }
        } else {
            for (uint32_t i = 1; i < v->nodes.len; ++i) {
                auto child = at(*v, i);
                if (i != parent && child.node->parent_idx == parent && child.node->key_len == key.size() &&
                    child.key() == key) return child;
            }
        }
        return {};
    }

    auto as_word_style() const && noexcept -> const openxml_resolved_run_style_t* = delete;
    [[nodiscard]] auto as_word_style() const & noexcept -> const openxml_resolved_run_style_t* {
        return ptr_ ? openxml_result_as_word_style(ptr_) : nullptr;
    }
    auto as_word_styles() const && noexcept -> const openxml_word_render_styles_view_t* = delete;
    [[nodiscard]] auto as_word_styles() const & noexcept -> const openxml_word_render_styles_view_t* {
        return ptr_ ? openxml_result_as_word_styles(ptr_) : nullptr;
    }
    auto as_word_numbering() const && noexcept -> const openxml_word_render_numbering_view_t* = delete;
    [[nodiscard]] auto as_word_numbering() const & noexcept -> const openxml_word_render_numbering_view_t* {
        return ptr_ ? openxml_result_as_word_numbering(ptr_) : nullptr;
    }
    auto as_word_layout() const && noexcept -> const openxml_word_render_layout_view_t* = delete;
    [[nodiscard]] auto as_word_layout() const & noexcept -> const openxml_word_render_layout_view_t* {
        return ptr_ ? openxml_result_as_word_layout(ptr_) : nullptr;
    }
    auto as_word_tables() const && noexcept -> const openxml_word_render_tables_view_t* = delete;
    [[nodiscard]] auto as_word_tables() const & noexcept -> const openxml_word_render_tables_view_t* {
        return ptr_ ? openxml_result_as_word_tables(ptr_) : nullptr;
    }
    auto as_word_text() const && noexcept -> const openxml_word_render_text_view_t* = delete;
    [[nodiscard]] auto as_word_text() const & noexcept -> const openxml_word_render_text_view_t* {
        return ptr_ ? openxml_result_as_word_text(ptr_) : nullptr;
    }
    auto as_word_fields() const && noexcept -> const openxml_word_render_fields_view_t* = delete;
    [[nodiscard]] auto as_word_fields() const & noexcept -> const openxml_word_render_fields_view_t* {
        return ptr_ ? openxml_result_as_word_fields(ptr_) : nullptr;
    }
    auto as_word_bookmarks() const && noexcept -> const openxml_word_render_bookmarks_view_t* = delete;
    [[nodiscard]] auto as_word_bookmarks() const & noexcept -> const openxml_word_render_bookmarks_view_t* {
        return ptr_ ? openxml_result_as_word_bookmarks(ptr_) : nullptr;
    }
    auto as_word_media() const && noexcept -> const openxml_word_render_media_view_t* = delete;
    [[nodiscard]] auto as_word_media() const & noexcept -> const openxml_word_render_media_view_t* {
        return ptr_ ? openxml_result_as_word_media(ptr_) : nullptr;
    }
    auto as_sheet_layout() const && noexcept -> const openxml_sheet_render_layout_view_t* = delete;
    [[nodiscard]] auto as_sheet_layout() const & noexcept -> const openxml_sheet_render_layout_view_t* {
        return ptr_ ? openxml_result_as_sheet_layout(ptr_) : nullptr;
    }
    auto as_sheet_styles() const && noexcept -> const openxml_sheet_render_styles_view_t* = delete;
    [[nodiscard]] auto as_sheet_styles() const & noexcept -> const openxml_sheet_render_styles_view_t* {
        return ptr_ ? openxml_result_as_sheet_styles(ptr_) : nullptr;
    }
    auto as_sheet_values() const && noexcept -> const openxml_sheet_render_values_view_t* = delete;
    [[nodiscard]] auto as_sheet_values() const & noexcept -> const openxml_sheet_render_values_view_t* {
        return ptr_ ? openxml_result_as_sheet_values(ptr_) : nullptr;
    }
    auto as_deck_presentation() const && noexcept -> const openxml_deck_render_presentation_view_t* = delete;
    [[nodiscard]] auto as_deck_presentation() const & noexcept -> const openxml_deck_render_presentation_view_t* {
        return ptr_ ? openxml_result_as_deck_presentation(ptr_) : nullptr;
    }
    auto as_deck_slide() const && noexcept -> const openxml_deck_render_slide_view_t* = delete;
    [[nodiscard]] auto as_deck_slide() const & noexcept -> const openxml_deck_render_slide_view_t* {
        return ptr_ ? openxml_result_as_deck_slide(ptr_) : nullptr;
    }

private:
    friend class NodePoolBuilder;
    struct LocalData {
        std::vector<openxml_value_node_t> nodes;
        std::string pool;
        openxml_result_view_t view = init_request<openxml_result_view_t>();
    };

    static auto readable(const openxml_result_view_t* v) noexcept -> bool {
        return v && v->nodes.ptr && v->nodes.elem_stride >= sizeof(openxml_value_node_t) &&
               v->nodes.elem_stride % alignof(openxml_value_node_t) == 0 &&
               reinterpret_cast<std::uintptr_t>(v->nodes.ptr) % alignof(openxml_value_node_t) == 0 &&
               v->nodes.len <= SIZE_MAX / v->nodes.elem_stride;
    }

    auto at(const openxml_result_view_t& v, uint32_t index) const noexcept -> ValueNodeView {
        const auto* base = static_cast<const uint8_t*>(v.nodes.ptr);
        const auto* bytes = base + static_cast<std::size_t>(index) * v.nodes.elem_stride;
        return {reinterpret_cast<const openxml_value_node_t*>(bytes), to_sv(v.utf8_pool), this, index};
    }

    // Index zero is the root, so zero also serves as the end of every child chain.
    struct ChildIndex {
        struct Links { uint32_t first, next; };
        std::unique_ptr<Links[]> links;
        std::unique_ptr<uint32_t[]> buckets;
        uint32_t mask = 0;
    };

    auto index_for(const openxml_result_view_t& v) const noexcept -> const ChildIndex* {
        const uint32_t count = v.nodes.len;
        if (count <= 32 || count >= (1u << 29)) return nullptr;
        if constexpr (sizeof(std::size_t) == 4) {
            if (count > (1u << 26)) return nullptr;
        }
        if (const auto* cached = child_index_.load(std::memory_order_acquire)) return cached;
        uint32_t cap = 64;
        while (cap < count * 2u) cap <<= 1;
        auto built = std::unique_ptr<ChildIndex>(new (std::nothrow) ChildIndex);
        if (!built) return nullptr;
        built->links.reset(new (std::nothrow) ChildIndex::Links[count]{});
        built->buckets.reset(new (std::nothrow) uint32_t[cap]{});
        if (!built->links || !built->buckets) return nullptr;
        built->mask = cap - 1u;
        // Prepend in reverse order. Later visits to a duplicate key replace the
        // bucket with the earlier sibling, matching the linear first-match path.
        for (uint32_t i = count - 1; i != 0; --i) {
            const auto child = at(v, i);
            const auto parent = child.node->parent_idx;
            if (parent >= count || parent == i) continue;
            built->links[i].next = std::exchange(built->links[parent].first, i);
            const auto key = child.key();
            if (key.size() != child.node->key_len) continue;
            auto slot = static_cast<uint32_t>(hash_parent_key(parent, key)) & built->mask;
            while (const auto existing = built->buckets[slot]) {
                const auto other = at(v, existing);
                if (other.node->parent_idx == parent && other.key() == key) break;
                slot = (slot + 1u) & built->mask;
            }
            built->buckets[slot] = i;
        }
        ChildIndex* expected = nullptr;
        if (child_index_.compare_exchange_strong(expected, built.get(), std::memory_order_acq_rel,
                                                  std::memory_order_acquire)) return built.release();
        return expected;
    }

    template <typename Visit>
    void visit_children(uint32_t parent, Visit visit) const {
        const auto* v = as_value();
        if (!readable(v) || parent >= v->nodes.len) return;
        if (const auto* idx = index_for(*v)) {
            for (auto i = idx->links[parent].first; i; i = idx->links[i].next) {
                if (!visit(at(*v, i))) break;
            }
        } else {
            for (uint32_t i = 1; i < v->nodes.len; ++i) {
                const auto child = at(*v, i);
                if (i != parent && child.node->parent_idx == parent && !visit(child)) break;
            }
        }
    }

    static auto hash_parent_key(uint32_t parent_idx, std::string_view key) noexcept -> uint64_t {
        uint64_t h = 14695981039346656037ULL ^ (static_cast<uint64_t>(parent_idx) * 0x9e3779b97f4a7c15ULL);
        for (unsigned char c : key) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h;
    }
    detail::EnvRef env_anchor_;
    openxml_result_t* ptr_ = nullptr;
    std::unique_ptr<LocalData> local_;
    mutable std::atomic<ChildIndex*> child_index_{nullptr};
};

inline auto ValueNodeView::child(std::string_view child_key) const noexcept -> ValueNodeView {
    return (node && owner && index != UINT32_MAX) ? owner->find_child(index, child_key) : ValueNodeView{};
}

inline auto ValueNodeView::at(std::size_t child_pos) const noexcept -> ValueNodeView {
    return (node && owner && index != UINT32_MAX) ? owner->nth_child(index, child_pos) : ValueNodeView{};
}

inline auto ValueNodeView::child_count() const noexcept -> std::size_t {
    return (node && owner && index != UINT32_MAX) ? owner->child_count(index) : 0;
}

inline auto ValueNodeView::children() const -> std::vector<ValueNodeView> {
    return (node && owner && index != UINT32_MAX) ? owner->children(index) : std::vector<ValueNodeView>{};
}

/// @brief Preorder Class B flat openxml_value_tree_t builder for nested command inputs.
class NodePoolBuilder {
public:
    static constexpr uint32_t kNoParent = UINT32_MAX;

    auto add_array(uint32_t parent_idx = kNoParent, std::string_view key = {}) -> uint32_t {
        return push(OPENXML_VALUE_KIND_ARRAY, parent_idx, key, {}, 0, 0.0);
    }
    auto add_object(uint32_t parent_idx = kNoParent, std::string_view key = {}) -> uint32_t {
        return push(OPENXML_VALUE_KIND_OBJECT, parent_idx, key, {}, 0, 0.0);
    }
    auto add_text(uint32_t parent_idx, std::string_view value, std::string_view key = {}) -> uint32_t {
        return push(OPENXML_VALUE_KIND_TEXT, parent_idx, key, value, 0, 0.0);
    }
    auto add_integer(uint32_t parent_idx, int64_t value, std::string_view key = {}) -> uint32_t {
        return push(OPENXML_VALUE_KIND_INTEGER, parent_idx, key, {}, value, 0.0);
    }
    auto add_number(uint32_t parent_idx, double value, std::string_view key = {}) -> uint32_t {
        return push(OPENXML_VALUE_KIND_NUMBER, parent_idx, key, {}, 0, value);
    }
    auto add_bool(uint32_t parent_idx, bool value, std::string_view key = {}) -> uint32_t {
        return push(OPENXML_VALUE_KIND_BOOL, parent_idx, key, {}, value ? 1 : 0, 0.0);
    }
    auto add_null(uint32_t parent_idx, std::string_view key = {}) -> uint32_t {
        return push(OPENXML_VALUE_KIND_NIL, parent_idx, key, {}, 0, 0.0);
    }

    /// @brief Convenience helper for 2D string matrices (e.g. Word/Deck table data).
    [[nodiscard]] static auto from_table(const std::vector<std::vector<std::string>>& rows) -> NodePoolBuilder {
        NodePoolBuilder b;
        const auto root = b.add_array();
        for (const auto& row : rows) {
            const auto r = b.add_array(root);
            for (const auto& cell : row) {
                (void)b.add_text(r, cell);
            }
        }
        return b;
    }

    /// @brief Convenience helper for 1D string arrays (e.g. list items, cells).
    [[nodiscard]] static auto from_strings(std::span<const std::string_view> items) -> NodePoolBuilder {
        NodePoolBuilder b;
        const auto root = b.add_array();
        for (const auto item : items) {
            (void)b.add_text(root, item);
        }
        return b;
    }

    /// @brief Convenience helper for flat string key-value objects (e.g. template fill dictionaries).
    [[nodiscard]] static auto from_kv(std::span<const std::pair<std::string_view, std::string_view>> pairs)
        -> NodePoolBuilder {
        NodePoolBuilder b;
        const auto root = b.add_object();
        for (const auto& [k, v] : pairs) {
            (void)b.add_text(root, v, k);
        }
        return b;
    }

    [[nodiscard]] static auto from_kv(
                                      std::initializer_list<std::pair<std::string_view, std::string_view>> pairs) -> NodePoolBuilder {
        return from_kv(std::span<const std::pair<std::string_view, std::string_view>>(pairs.begin(), pairs.size()));
    }

    /// Move the pool into a navigable, owned tree without a C result handle.
    /// The root is node zero. Command inputs should still use ABI preorder.
    [[nodiscard]] auto build() && -> ValueTree {
        ValueTree result;
        if (invalid_) return result;
        result.local_ = std::make_unique<ValueTree::LocalData>();
        auto& data = *result.local_;
        data.nodes = std::move(nodes_);
        data.pool = std::move(utf8_);
        data.view.nodes = make_slice(data.nodes.data(), data.nodes.size());
        data.view.utf8_pool = to_str(data.pool);
        return result;
    }

    /// Borrow the descriptors and text until the next mutation or destruction.
    auto view() const && noexcept -> openxml_value_tree_t = delete;
    [[nodiscard]] auto view() const & noexcept -> openxml_value_tree_t {
        if (invalid_) return {};
        auto tree = init_request<openxml_value_tree_t>();
        tree.nodes = make_slice(nodes_.data(), nodes_.size());
        tree.utf8_pool = to_str(utf8_);
        return tree;
    }

    [[nodiscard]] auto empty() const noexcept -> bool { return nodes_.empty(); }
    [[nodiscard]] auto ok() const noexcept -> bool { return !invalid_; }

private:
    auto push(uint8_t kind, uint32_t parent_idx, std::string_view key, std::string_view text,
              int64_t integer_value, double number_value) -> uint32_t {
        if (nodes_.size() >= UINT32_MAX || key.size() > UINT32_MAX - utf8_.size() ||
            text.size() > UINT32_MAX - utf8_.size() - key.size()) {
            invalid_ = true;
            return kNoParent;
        }
        const auto idx = static_cast<uint32_t>(nodes_.size());
        openxml_value_node_t n{};
        n.integer_value = integer_value;
        n.number_value = number_value;
        n.parent_idx = parent_idx;
        if (!key.empty()) {
            n.key_offset = static_cast<uint32_t>(utf8_.size());
            n.key_len = static_cast<uint32_t>(key.size());
            utf8_.append(key);
        }
        if (!text.empty()) {
            n.text_offset = static_cast<uint32_t>(utf8_.size());
            n.text_len = static_cast<uint32_t>(text.size());
            utf8_.append(text);
        }
        n.kind = kind;
        nodes_.push_back(n);
        return idx;
    }

    bool invalid_ = false;
    std::vector<openxml_value_node_t> nodes_;
    std::string utf8_;
};

/// @brief Builder for openxml_env_options_t budget configuration.
class EnvOptions {
public:
    EnvOptions() noexcept : opts_(init_request<openxml_env_options_t>()) {}

    auto shared_baseline(uint64_t bytes) noexcept -> EnvOptions& {
        opts_.shared_baseline = bytes;
        opts_.present_bits[0] |= UINT64_C(1) << 0;
        return *this;
    }
    auto private_chunks(uint64_t bytes) noexcept -> EnvOptions& {
        opts_.private_chunks = bytes;
        opts_.present_bits[0] |= UINT64_C(1) << 1;
        return *this;
    }
    auto undo(uint64_t bytes) noexcept -> EnvOptions& {
        opts_.undo = bytes;
        opts_.present_bits[0] |= UINT64_C(1) << 2;
        return *this;
    }
    auto staging(uint64_t bytes) noexcept -> EnvOptions& {
        opts_.staging = bytes;
        opts_.present_bits[0] |= UINT64_C(1) << 3;
        return *this;
    }
    auto decompress(uint64_t bytes) noexcept -> EnvOptions& {
        opts_.decompress = bytes;
        opts_.present_bits[0] |= UINT64_C(1) << 4;
        return *this;
    }
    auto pinned_views(uint64_t bytes) noexcept -> EnvOptions& {
        opts_.pinned_views = bytes;
        opts_.present_bits[0] |= UINT64_C(1) << 5;
        return *this;
    }
    auto blob_leases(uint64_t bytes) noexcept -> EnvOptions& {
        opts_.blob_leases = bytes;
        opts_.present_bits[0] |= UINT64_C(1) << 6;
        return *this;
    }

    [[nodiscard]] auto raw() const noexcept -> const openxml_env_options_t* { return &opts_; }

private:
    openxml_env_options_t opts_;
};

class Document;

/// @brief Owning RAII wrapper over openxml_env_t*.
class Env {
public:
    Env() noexcept = default;
    Env(const Env&) = delete;
    auto operator=(const Env&) -> Env& = delete;

    Env(Env&& other) noexcept = default;
    auto operator=(Env&& other) noexcept -> Env& = default;

    ~Env() { reset(); }

    [[nodiscard]] static auto create(const EnvOptions* options = nullptr) -> Result<Env> {
        openxml_env_t* p = nullptr;
        const auto rc = openxml_env_create(options ? options->raw() : nullptr, &p);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return adopt(p);
    }

    /// @brief Take ownership of a fresh environment with no outstanding children.
    /// On allocation failure the raw handle is destroyed before returning the error.
    [[nodiscard]] static auto adopt(openxml_env_t* p) noexcept -> Result<Env> {
        if (!p) return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        detail::EnvRef anchor(new (std::nothrow) detail::EnvAnchor(p));
        if (!anchor) {
            (void)openxml_env_destroy(p);
            return std::unexpected(Error::from_code(OPENXML_ERR_BUDGET_EXCEEDED));
        }
        Env env;
        env.anchor_ = std::move(anchor);
        return env;
    }

    [[nodiscard]] static auto create(const EnvOptions& options) -> Result<Env> {
        return create(&options);
    }

    /// @brief Explicitly release the environment and report OPENXML_ERR_ENV_BUSY if handles remain alive.
    ///        On BUSY the handle is retained so the caller may retry after releasing derived handles.
    [[nodiscard]] auto destroy() noexcept -> Status {
        if (!anchor_ || !anchor_->raw) {
            anchor_.reset();
            return {};
        }
        const auto rc = anchor_->destroy_explicit();
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        anchor_.reset();
        return {};
    }

    void reset() noexcept {
        anchor_.reset();
    }

    [[nodiscard]] auto get() const noexcept -> openxml_env_t* {
        return anchor_ ? anchor_->raw : nullptr;
    }
    [[nodiscard]] auto anchor() const noexcept -> const detail::EnvRef& { return anchor_; }
    explicit operator bool() const noexcept { return get() != nullptr; }

    [[nodiscard]] auto budget(uint32_t account) const -> Result<BudgetStats> {
        BudgetStats stats{};
        const auto rc = openxml_env_budget(get(), account, &stats.used, &stats.limit);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return stats;
    }

    [[nodiscard]] auto all_budgets_zero() const -> bool {
        if (!get()) {
            return true;
        }
        for (uint32_t acc = OPENXML_BUDGET_SHARED_BASELINE; acc <= OPENXML_BUDGET_BLOB_LEASES; ++acc) {
            auto b = budget(acc);
            if (!b || b->used != 0) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] auto set_recording(bool enable) -> Status {
        const auto rc = openxml_env_record(get(), enable ? 1u : 0u);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return {};
    }

    [[nodiscard]] auto create_cancel_token() const -> Result<CancelToken> {
        openxml_cancel_t* raw = nullptr;
        const auto rc = openxml_cancel_create(get(), &raw);
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return CancelToken(raw, anchor_);
    }

    [[nodiscard]] auto validate_package(std::span<const uint8_t> zip_bytes) const -> Status {
        const auto rc = openxml_package_validate(get(), zip_bytes.data(), static_cast<uint64_t>(zip_bytes.size()));
        if (rc != OPENXML_OK) {
            return std::unexpected(Error::from_code(rc));
        }
        return {};
    }

    [[nodiscard]] static auto can_unload() noexcept -> bool {
        return openxml_can_unload() != 0;
    }

    /// @brief Runtime C ABI operation catalog introspection escape hatch.
    [[nodiscard]] static auto operation_count() noexcept -> uint32_t {
        return openxml_operation_count();
    }

    [[nodiscard]] static auto operation_at(uint32_t index) noexcept -> const openxml_operation_info_t* {
        return openxml_operation_at(index);
    }

    [[nodiscard]] auto create_document() const -> Result<Document>;
    [[nodiscard]] auto create_word(const CancelToken* cancel = nullptr) const -> Result<Document>;
    [[nodiscard]] auto create_sheet(std::string_view initial_sheet_name = "Sheet1",
                                    const CancelToken* cancel = nullptr) const -> Result<Document>;
    [[nodiscard]] auto create_deck(int64_t width_emu = 12192000, int64_t height_emu = 6858000,
                                   const CancelToken* cancel = nullptr) const -> Result<Document>;
    [[nodiscard]] auto open(std::string_view utf8_path, const CancelToken* cancel = nullptr) const
        -> Result<Document>;
    template <typename Path>
        requires detail::PathArgument<Path>
    [[nodiscard]] auto open(const Path& path, const CancelToken* cancel = nullptr) const
        -> Result<Document>;
    [[nodiscard]] auto open_zip(std::span<const uint8_t> bytes, const CancelToken* cancel = nullptr) const
        -> Result<Document>;
    [[nodiscard]] auto open_zip_ex(std::span<const uint8_t> bytes, const openxml_open_options_t& options,
                                   const CancelToken* cancel = nullptr) const -> Result<Document>;
    [[nodiscard]] auto open_zip_file(std::string_view utf8_path, const CancelToken* cancel = nullptr) const
        -> Result<Document>;
    template <typename Path>
        requires detail::PathArgument<Path>
    [[nodiscard]] auto open_zip_file(const Path& path, const CancelToken* cancel = nullptr) const
        -> Result<Document>;
    [[nodiscard]] auto open_flat(std::string_view flat_xml, uint32_t session = OPENXML_SESSION_PACKAGE,
                                 const CancelToken* cancel = nullptr) const -> Result<Document>;

private:
    detail::EnvRef anchor_;
};

namespace detail {

[[nodiscard]] inline auto read_file_bytes(std::string_view utf8_path_str) -> Result<std::vector<uint8_t>> {
    if (utf8_path_str.empty() || utf8_path_str.find('\0') != std::string_view::npos)
        return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
    const auto path = utf8_path(utf8_path_str);
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        return std::unexpected(Error::from_code(OPENXML_ERR_PUBLISH_IO));
    }
    const auto size = in.tellg();
    if (size < 0) {
        return std::unexpected(Error::from_code(OPENXML_ERR_PUBLISH_IO));
    }
    std::vector<uint8_t> buf(static_cast<std::size_t>(size));
    in.seekg(0, std::ios::beg);
    if (!buf.empty() && !in.read(reinterpret_cast<char*>(buf.data()), size)) {
        return std::unexpected(Error::from_code(OPENXML_ERR_PUBLISH_IO));
    }
    return buf;
}

[[nodiscard]] inline auto write_file_bytes(std::string_view utf8_path_str, std::span<const uint8_t> bytes) -> Status {
    if (utf8_path_str.empty() || utf8_path_str.find('\0') != std::string_view::npos) {
        return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
    }
    const auto target = utf8_path(utf8_path_str);
    const auto io_error = [] { return std::unexpected(Error::from_code(OPENXML_ERR_PUBLISH_IO)); };
    const auto name = target.filename();
    if (name.empty()) return io_error();
    // Keep the temporary on the target filesystem. Only clean up a name we created exclusively.
    // A short, distinct sibling also works when the target is already at NAME_MAX.
    const auto parent = target.parent_path();
    const char* prefix = name.native().front() == '.' ? "_ox-" : ".ox-";
    static std::atomic<uint64_t> sequence{0};
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        const auto temp = parent / (prefix + std::to_string(stamp) + "-" +
                                     std::to_string(sequence.fetch_add(1, std::memory_order_relaxed)) + ".tmp");
        std::FILE* file{};
#ifdef _WIN32
        const auto rc = _wfopen_s(&file, temp.c_str(), L"wbx");
        if (rc == EEXIST) continue;
        if (rc != 0) return io_error();
#else
        const int fd = ::open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (fd < 0) {
            if (errno == EEXIST) continue;
            return io_error();
        }
        file = ::fdopen(fd, "wb");
        if (!file) ::close(fd);
#endif
        bool written = false;
        if (file) {
            written = (bytes.empty() || std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size()) &&
                      std::fflush(file) == 0;
            if (std::fclose(file) != 0) written = false;
        }
        std::error_code ec;
        if (written) {
            std::filesystem::rename(temp, target, ec);
            if (!ec) return {};
        }
        std::filesystem::remove(temp, ec);
        return io_error();
    }
    return io_error();
}

} // namespace detail

} // namespace openxml::fluent
