#pragma once

#include <openxml/c/openxml_abi.h>
#include "ox/Engine.hpp"
#if OPENXML_ENABLE_WORD
#include "ox/WordStoryCursor.hpp"
#endif
#include <algorithm>
#include <cstring>
#include <mutex>
#include <optional>
#ifdef _WIN32
#include <malloc.h>
#endif
#include "FlightRecorder.hpp"
#ifdef OPENXML_HANDLE_PROBES
#include "HandleProbe.hpp"
#endif

struct openxml_env_t : ox::Environment { using ox::EnvControlBlock::EnvControlBlock; };
namespace ox::abi {
enum class Destination { Memory, File, Stream };
struct Publication {
    Blob principal, client, path, expected;
    uint64_t epoch{};
    Sha256Hex digest{};
    uint32_t format{};
    Destination destination{};
    openxml_publish_receipt_t receipt{};
};
int lease(Environment&, Expected<Blob>, openxml_blob_lease_t**) noexcept;
int validate_text(openxml_str_t) noexcept;
}
#if OPENXML_ENABLE_SHEET
struct SheetExportContext {
    std::unique_lock<std::mutex>& lock;
    ox::SheetExport archive;
    openxml_edit_receipt_t receipt{};
};
#endif
struct openxml_doc_t : ox::Document {
#if OPENXML_ENABLE_SHEET
    SheetExportContext* sheet_export{}; // set only on a private, synchronous command draft
#endif
    mutable std::mutex gate;
    ox::HybridTxEngine writer;
    ox::HybridTxEngine* active_writer{};
    ox::abi::FlightRecorder recorder;
    ox::abi::FlightRecorder* log{&recorder};
    ox::Blob source;
    ox::Blob last_captured_blob;
    bool source_flat{};
    std::atomic<uint32_t> live_claim{0}; // 0=unbound, 1=attached, 2=taken
    // Protected by gate. Only the current live claim can reserve a mutation.
    enum class LiveOperation { Idle, Syncing, Publishing };
    LiveOperation live_operation{LiveOperation::Idle};
    ox::Vec<ox::abi::Publication> publications;
    explicit openxml_doc_t(ox::Environment& e) noexcept
        : Document(e), recorder(e), publications(e.memory, ox::Budget::undo) {}
};
struct openxml_view_t {
    ox::Environment& env;
    ox::ImmutableRenderSnapshot snapshot;
#if OPENXML_ENABLE_WORD
    // One optional continuation per view, destroyed before the pinned image.
    mutable std::mutex story_gate;
    mutable ox::WordStoryPageCursor story_cursor;
#endif
    explicit openxml_view_t(ox::Environment& e) noexcept : env(e), snapshot(e) {}
};
struct openxml_result_t {
    ox::Environment& env;
    ox::Arena arena;
    openxml_resolved_run_style_t* style{};
    openxml_result_view_t* value{};
    openxml_sheet_render_layout_view_t* sheet_layout{};
    openxml_sheet_render_styles_view_t* sheet_styles{};
    openxml_sheet_render_values_view_t* sheet_values{};
    openxml_deck_render_presentation_view_t* deck_presentation{};
    openxml_deck_render_slide_view_t* deck_slide{};
    openxml_word_render_styles_view_t* word_styles{};
    openxml_word_render_numbering_view_t* word_numbering{};
    openxml_word_render_layout_view_t* word_layout{};
    openxml_word_render_tables_view_t* word_tables{};
    openxml_word_render_text_view_t* word_text{};
    openxml_word_render_fields_view_t* word_fields{};
    openxml_word_render_bookmarks_view_t* word_bookmarks{};
    openxml_word_render_media_view_t* word_media{};
    // inspect() constructs the style and copies both strings before publication.
    alignas(8) std::byte inline_buf[256];
    explicit openxml_result_t(ox::Environment& e) noexcept : env(e), arena(e.memory, ox::Budget::blob_leases) {}
};
struct openxml_cancel_t {
    ox::Environment& env;
    std::atomic_bool requested{};
    explicit openxml_cancel_t(ox::Environment& e) noexcept : env(e) {}
};
struct openxml_blob_lease_t {
    ox::Environment& env;
    ox::Blob blob;
    std::size_t debit{};
    ~openxml_blob_lease_t() { env.memory.refund(ox::Budget::blob_leases, debit); }
    explicit openxml_blob_lease_t(ox::Environment& e, ox::Blob value) noexcept : env(e), blob(std::move(value)) {}
};
struct openxml_error_t {
    ox::Environment& env;
    openxml_error_detail_t detail{};
    openxml_error_t(ox::Environment&, int, unsigned, unsigned, ox::Text) noexcept;
};

namespace ox::abi {
int status(InternalError e) noexcept;
inline int status(Expected<void> r) noexcept { return r ? OPENXML_OK : status(r.error()); }

template<class T> bool aligned(const T* p) noexcept {
    return p && reinterpret_cast<uintptr_t>(p) % alignof(T) == 0;
}

template<class T>
inline int copy_extensible_prefix(const T* src, size_t min_size, T& out, uint32_t& caller_size) noexcept {
    if (!aligned(src)) return OPENXML_ERR_INVALID_ARGUMENT;
    const uintptr_t addr = reinterpret_cast<uintptr_t>(src);
    if (min_size > UINTPTR_MAX - addr) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    uint32_t size{};
    std::memcpy(&size, src, sizeof(size));
    if (size < min_size || size < sizeof(openxml_hdr_t) || size > UINTPTR_MAX - addr)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    out = {};
    std::memcpy(&out, src, std::min<size_t>(size, sizeof(T)));
    if (out.hdr.flags || out.hdr.abi_minor > OPENXML_ABI_MINOR) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    out.hdr.struct_size = sizeof(T);
    caller_size = size;
    return OPENXML_OK;
}

#include "generated/input_prefix.inc"

template<class T>
inline bool ptr_pad_zero([[maybe_unused]] const T& v) noexcept {
#if UINTPTR_MAX == 0xFFFFFFFFu
    return v._ptr_pad_ptr == 0;
#else
    return true;
#endif
}

template<size_t N>
inline bool has_unknown_bits(const uint64_t (&bits)[N], uint64_t word0_mask) noexcept {
    if ((bits[0] & ~word0_mask) != 0) return true;
    for (size_t i = 1; i < N; ++i) {
        if (bits[i] != 0) return true;
    }
    return false;
}

template<class T>
inline void write_extensible_output(T* out, uint32_t caller_size, const T& full) noexcept {
    const size_t copy_bytes = std::min<size_t>(caller_size, sizeof(T));
    std::memcpy(out, &full, copy_bytes);
    if (caller_size > sizeof(T)) {
        std::memset(reinterpret_cast<unsigned char*>(out) + sizeof(T), 0, caller_size - sizeof(T));
    }
}

// Generations are unique across types. A zero cursor permanently closes
// issuance, including when the last range ends at UINTPTR_MAX.
struct Registry {
    std::atomic<uintptr_t> next{1};
    std::atomic_size_t environments{};

    uintptr_t issue() noexcept {
        // Keep 32-bit generations dense even for short-lived threads.
        constexpr uintptr_t batch = sizeof(uintptr_t) > 4 ? 64 : 1;
        static thread_local uintptr_t cursor{}, end{};
        if (cursor == end) {
            uintptr_t after;
            auto first = next.load(std::memory_order_relaxed);
            do {
                if (!first) return 0;
                after = first > UINTPTR_MAX - batch ? 0 : first + batch;
            } while (!next.compare_exchange_weak(first, after, std::memory_order_relaxed));
            end = after;
            cursor = first;
        }
        return cursor++;
    }
};
inline Registry registry;

template<class T> struct Node {
    // Publication, pinning and revocation of a token always use the same
    // bucket. Dropping the last pin can run destructors and must happen outside.
    // Result lookups finish under the bucket lock. Pin disallows longer
    // operations on these nodes. A borrowed style still requires its caller
    // to keep the result alive until the style is no longer in use.
    static constexpr bool scoped_only = std::is_same_v<T, openxml_result_t>;
    static constexpr bool shared_readers = std::is_same_v<T, openxml_view_t>;
    using Gate = std::conditional_t<shared_readers, ReaderGate, StripeMutex>;
    struct alignas(64) Bucket {
        Gate gate;
        Node* head{};
        auto read_gate() noexcept -> StripeMutex& {
            if constexpr (shared_readers) return gate.local();
            else return gate;
        }
        Node** find(uintptr_t token) noexcept {
            auto** link = &head;
            while (*link && (*link)->id != token) link = &(*link)->next;
            return link;
        }
    };
    static Bucket& bucket(uintptr_t token) noexcept {
        // A view bucket holds a mutex per lane. Use a smaller prime so
        // successive batches of generations still spread across the table.
        static Bucket table[shared_readers ? 31 : 257];
        // Keep a short run from a thread's generation batch on one result
        // bucket. The full token is still checked for every lookup and revoke.
        if constexpr (scoped_only && sizeof(uintptr_t) > 4) token = (token - 1) / 8;
        return table[token % std::size(table)];
    }
    Node* next{};
    std::atomic_size_t pins{1}; // the public handle owns the first pin
    uintptr_t id{};
    Budget budget;
    unsigned lane{};
    T object;

    auto lease_count(Environment& env) noexcept -> std::atomic_size_t& {
        if constexpr (scoped_only) return env.results[lane].count;
        else return env.leases;
    }

    template<class... Args>
    Node(Budget b, Args&&... args) noexcept : budget(b), object(std::forward<Args>(args)...) {}
    void drop() noexcept {
        if constexpr (!scoped_only) {
            if (pins.fetch_sub(1, std::memory_order_acq_rel) != 1) return;
        }
        if constexpr (std::is_same_v<T, openxml_env_t>) {
            std::destroy_at(this);
#ifdef _WIN32
            _aligned_free(this);
#else
            std::free(this);
#endif
            --registry.environments;
        } else {
            auto& env = object.env;
            auto b = budget;
            auto& leases = lease_count(env);
            std::destroy_at(this);
            env.memory.release(b, this, sizeof(Node));
            leases.fetch_sub(1, std::memory_order_release);
        }
    }
    T* publish_with_id(uintptr_t reserved_id) noexcept {
        if (!reserved_id) return nullptr;
        id = reserved_id;
        if constexpr (shared_readers) object.snapshot.track(id);
        auto& slot = bucket(id);
        std::lock_guard lock(slot.gate);
        next = std::exchange(slot.head, this);
        return reinterpret_cast<T*>(id);
    }
    T* publish() noexcept {
        return publish_with_id(registry.issue());
    }
};

// Only for short, synchronous immutable reads without callbacks. Never take
// another lock of the same type inside this scope. Long reads use Pin instead.
template<class T, class Read>
auto read_locked(const T* key, Read read) noexcept {
    const auto id = reinterpret_cast<uintptr_t>(key);
    auto& slot = Node<T>::bucket(id);
    std::lock_guard lock(slot.read_gate());
    auto* node = *slot.find(id);
    return read(node ? &node->object : nullptr);
}

template<class T, class Gate>
auto lock_registry(Gate& gate, [[maybe_unused]] const void* slot) noexcept {
#ifdef OPENXML_HANDLE_PROBES
    if constexpr (std::is_same_v<T, openxml_view_t>) return probe::TimedLock(gate, slot);
    else
#endif
    return std::lock_guard(gate);
}

template<class T> class Pin {
    static_assert(!Node<T>::scoped_only, "Use read_locked for result handles");
    Node<T>* node_{};
public:
    explicit Pin(const T* key) noexcept {
        if (!key) return;
        const auto id = reinterpret_cast<uintptr_t>(key);
        auto& slot = Node<T>::bucket(id);
        auto lock = lock_registry<T>(slot.read_gate(), &slot);
        node_ = *slot.find(id);
        if (node_) node_->pins.fetch_add(1, std::memory_order_relaxed);
    }
    Pin(const Pin&) = delete;
    auto operator=(const Pin&) -> Pin& = delete;
    ~Pin() { if (node_) node_->drop(); }
    explicit operator bool() const noexcept { return node_ != nullptr; }
    T* operator->() const noexcept { return &node_->object; }
    T& operator*() const noexcept { return node_->object; }
    uintptr_t id() const noexcept { return node_->id; }
};

template<class T> class NodePin {
    Node<T>* node_{};
public:
    NodePin() noexcept = default;
    explicit NodePin(Node<T>* node, bool add_ref = false) noexcept : node_(node) {
        if (node_ && add_ref) node_->pins.fetch_add(1, std::memory_order_relaxed);
    }
    NodePin(const NodePin&) = delete;
    auto operator=(const NodePin&) -> NodePin& = delete;
    NodePin(NodePin&& other) noexcept : node_(std::exchange(other.node_, nullptr)) {}
    auto operator=(NodePin&& other) noexcept -> NodePin& {
        if (this != &other) {
            reset();
            node_ = std::exchange(other.node_, nullptr);
        }
        return *this;
    }
    ~NodePin() { reset(); }
    void reset() noexcept {
        if (node_) {
            node_->drop();
            node_ = nullptr;
        }
    }
    explicit operator bool() const noexcept { return node_ != nullptr; }
    T* operator->() const noexcept { return &node_->object; }
    T& operator*() const noexcept { return node_->object; }
    Node<T>* raw() const noexcept { return node_; }
    uintptr_t id() const noexcept { return node_ ? node_->id : 0; }
    NodePin clone() const noexcept { return NodePin(node_, true); }
};

template<class T> Node<T>* extract(T* key) noexcept {
    if (!key) return nullptr;
    const auto id = reinterpret_cast<uintptr_t>(key);
    auto& slot = Node<T>::bucket(id);
    std::lock_guard lock(slot.gate);
    auto** link = slot.find(id);
    Node<T>* node = *link;
    if (!node) return nullptr;
    if constexpr (std::is_same_v<T, openxml_env_t>) {
        if (node->pins.load() != 1 || node->object.busy()) return nullptr;
    }
    *link = node->next;
    node->next = nullptr;
    return node;
}

template<class T> int revoke(T* key) noexcept {
    Node<T>* node;
    {
        const auto id = reinterpret_cast<uintptr_t>(key);
        auto& slot = Node<T>::bucket(id);
        auto lock = lock_registry<T>(slot.gate, &slot);
        auto** link = slot.find(id);
        node = *link;
        if (!node) return OPENXML_ERR_STALE_LOCATOR;
        if constexpr (std::is_same_v<T, openxml_env_t>) {
            if (node->pins.load() != 1 || node->object.busy()) return OPENXML_ERR_ENV_BUSY;
        }
        *link = node->next;
    }
    node->drop();
    return OPENXML_OK;
}

template<class T, class Init, class... Args>
int acquire_initialized(Environment& env, Budget b, T** out, Init init, Args&&... args) noexcept {
    *out = nullptr;
    auto mem = env.memory.allocate(b, sizeof(Node<T>));
    if (!mem) return status(mem.error());
    auto node = std::construct_at(static_cast<Node<T>*>(*mem), b, std::forward<Args>(args)...);
    if constexpr (Node<T>::scoped_only) node->lane = reader_lane();
    node->lease_count(env).fetch_add(1, std::memory_order_relaxed);
    if (int code = init(node->object)) {
        node->drop();
        return code;
    }
    if ((*out = node->publish())) return OPENXML_OK;
    node->drop();
    return OPENXML_ERR_BUDGET_EXCEEDED;
}

template<class T, class... Args>
int acquire(Environment& env, Budget b, T** out, Args&&... args) noexcept {
    return acquire_initialized(env, b, out, [](T&) { return OPENXML_OK; }, std::forward<Args>(args)...);
}

struct Cancellation {
    Pin<openxml_cancel_t> pin;
    bool valid;
    explicit Cancellation(const openxml_cancel_t* token, Environment& env) noexcept
        : pin(token), valid(!token || (pin && &pin->env == &env)) {}
    Cancel get() const noexcept { return {pin ? &pin->requested : nullptr}; }
    int check() const noexcept {
        if (!valid) return OPENXML_ERR_STALE_LOCATOR;
        return get().requested() ? OPENXML_ERR_CANCELLED : OPENXML_OK;
    }
};

int report(Environment& env, int code, unsigned op, unsigned phase, Text path, openxml_error_t** out) noexcept;
bool is_valid_sha256_hex(ox::Text s) noexcept;
bool sha256_hex_equal(ox::Text a, ox::Text b) noexcept;
struct SessionExecContext {
    int (*precheck)(void* ctx, const openxml_doc_t& doc, uint64_t doc_rev) noexcept{};
    void* precheck_ctx{};
    std::optional<uint64_t> committed_revision{};
};

int exec_document_command(openxml_doc_t& doc, openxml_tx_t* tx, uint32_t op_id,
                          const void* req, void* out_receipt, openxml_error_t** out_err,
                          const openxml_cancel_t* cancel,
                          SessionExecContext* session_ctx = nullptr, openxml_doc_t* public_key = nullptr) noexcept;
int materialize_live_patch_intent(const openxml_view_t& view, ox::Text host_token,
                                  uint64_t base_revision, ox::Text expected_selection_hash,
                                  ox::Text target_part_uri, bool require_base_hash_match,
                                  const ox::Sha256Hex* anchored_base_hash,
                                  openxml_live_patch_info_t* out_info,
                                  openxml_blob_lease_t** out_payload,
                                  openxml_result_t** out_result,
                                  ox::Cancel cancel, ox::Sha256Hex* target_sha = nullptr,
                                  unsigned* phase = nullptr) noexcept;
} // namespace ox::abi
