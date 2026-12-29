#include "ox/Engine.hpp"
#include "PackageRoot.hpp"

namespace ox {
namespace {
constexpr auto conflict = std::unexpected(InternalError::Conflict);
constexpr auto read_only = std::unexpected(InternalError::ReadOnly);
constexpr auto quarantined = std::unexpected(InternalError::Quarantined);
}

struct HybridTxEngine::Checkpoint {
    struct Delta {
        std::size_t slot;
        opc::Part previous;
    };
    Document image;
    Vec<Delta> undo;
    uint64_t revision{};
    Checkpoint* previous;
    uint64_t id;
    std::size_t recorded;
    bool packaged{true};
    Checkpoint(Environment& env, Checkpoint* top, uint64_t mark, std::size_t commands, bool pkg) noexcept
        : image(env), undo(env.memory, Budget::undo), previous(top), id(mark), recorded(commands), packaged(pkg) {}

    // One immutable before-image per touched part *since this mark*. The
    // next outer mark is relative to this one, not to the current draft.
    auto remember(std::size_t slot, const opc::Part& part) noexcept -> Expected<void> {
        for (std::size_t i = 0; i < undo.size(); ++i)
            if (undo[i].slot == slot) return {};
        return undo.push({slot, part});
    }
    bool matches(const Document& doc) const noexcept {
        if (!packaged || !doc.packaged()) return true;
        const auto& parts = doc.parts_->items;
        for (std::size_t i = 0; i < undo.size(); ++i) {
            const auto& d = undo[i];
            if (d.slot >= parts.size() || parts[d.slot].key.text() != d.previous.key.text()) return false;
            if (!parts.unique(d.slot)) return false;
        }
        return true;
    }
    void apply(Document& doc) const noexcept {
        if (image.packaged() || !packaged) {
            Document copy(doc.env);
            // Only reached after validating ownership; swap is noexcept.
            doc.exchange(const_cast<Document&>(image));
            return;
        }
        for (std::size_t i = 0; i < undo.size(); ++i) {
            const auto& d = undo[i];
            auto part = doc.parts_->items.edit(d.slot);
            // Every affected page was pre-detached on write or snapshot.
            doc.parts_->payload_bytes -= (*part)->retained_bytes();
            **part = d.previous;
            doc.parts_->payload_bytes += (*part)->retained_bytes();
        }
        doc.revision = revision;
    }
};

void HybridTxEngine::pop() noexcept {
    auto node = std::exchange(saved_, saved_->previous);
    auto& alloc = node->image.env.memory;
    std::destroy_at(node);
    alloc.release(Budget::undo, node, sizeof(Checkpoint));
}
HybridTxEngine::~HybridTxEngine() {
#if OPENXML_ENABLE_WORD
    discard_paragraphs();
#endif
    while (saved_) pop();
}

auto HybridTxEngine::begin(Document& root, Document& draft, uint64_t owner) noexcept -> Expected<void> {
    if (!readable()) return quarantined;
    if (!writable_) return read_only;
    if (state_ != WriteState::Ready || &root == &draft || root.revision == UINT64_MAX) return conflict;
    if (auto r = draft.clone(root); !r) return r;
    owner_ = owner;
    base_ = root.revision;
    state_ = WriteState::Editing;
    return {};
}

auto HybridTxEngine::savepoint(Document& draft, std::size_t recorded) noexcept -> Expected<uint64_t> {
    if (state_ != WriteState::Editing || !next_mark_) return conflict;
#if OPENXML_ENABLE_WORD
    if (auto r = flush_paragraphs(draft); !r) return std::unexpected(r.error());
#endif
    auto& alloc = draft.env.memory;
    auto mem = alloc.allocate(Budget::undo, sizeof(Checkpoint));
    if (!mem) return std::unexpected(mem.error());
    auto node = std::construct_at(static_cast<Checkpoint*>(*mem), draft.env, saved_, next_mark_, recorded, draft.packaged());
    node->revision = draft.revision;
    if (!draft.packaged()) {
        if (auto r = node->image.clone(draft); !r) {
            std::destroy_at(node);
            alloc.release(Budget::undo, node, sizeof(Checkpoint));
            return std::unexpected(r.error());
        }
    }
    saved_ = node;
    return next_mark_++;
}

auto HybridTxEngine::before_replace(const Document& draft, std::size_t index, Cancel)
    noexcept -> Expected<void> {
    if (state_ != WriteState::Editing) return conflict;
    if (!saved_ || saved_->image.packaged() || !saved_->packaged) return {};
    // Preflight the page split too. Local rewind must never allocate.
    auto slot = draft.parts_->items.edit(index);
    if (!slot) return std::unexpected(slot.error());
    return saved_->remember(index, **slot);
}

auto HybridTxEngine::before_structural(const Document& draft, Cancel cancel) noexcept -> Expected<void> {
    if (state_ != WriteState::Editing) return conflict;
    if (!saved_ || saved_->image.packaged() || !saved_->packaged) return {};
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    // Snapshot only the innermost active mark before a directory add/remove.
    // Replay its local deltas onto the snapshot and pre-detach pages used by
    // outer local-undo marks so rewinding across this barrier never allocates.
    Document snapshot(draft.env);
    if (auto r = snapshot.clone(draft); !r) return r;
    for (std::size_t i = 0; i < saved_->undo.size(); ++i) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& d = saved_->undo[i];
        auto part = snapshot.parts_->items.edit(d.slot);
        if (!part) return std::unexpected(part.error());
        snapshot.parts_->payload_bytes -= (*part)->retained_bytes();
        **part = d.previous;
        snapshot.parts_->payload_bytes += (*part)->retained_bytes();
    }
    snapshot.revision = saved_->revision;
    for (auto mark = saved_->previous; mark && mark->packaged && !mark->image.packaged(); mark = mark->previous) {
        for (std::size_t i = 0; i < mark->undo.size(); ++i) {
            if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
            const auto& d = mark->undo[i];
            if (d.slot >= snapshot.parts_->items.size() ||
                snapshot.parts_->items[d.slot].key.text() != d.previous.key.text()) {
                return conflict;
            }
            if (auto part = snapshot.parts_->items.edit(d.slot); !part) {
                return std::unexpected(part.error());
            }
        }
    }
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    saved_->image.exchange(snapshot);
    saved_->undo = Vec<Checkpoint::Delta>(draft.env.memory, Budget::undo);
    return {};
}

auto HybridTxEngine::rewind(Document& draft, uint64_t mark) noexcept -> Expected<std::size_t> {
    if (state_ != WriteState::Editing) return conflict;
    auto node = saved_;
    while (node && node->id != mark) node = node->previous;
    if (!node) return std::unexpected(InternalError::Stale);
    auto recorded = node->recorded;
    const Document* source = &draft;
    for (auto p = saved_; p != node->previous; p = p->previous) {
        if (p->image.packaged() || !p->packaged) source = &p->image;
        if (!p->matches(*source)) return conflict;
    }
    const auto stop = node->previous;
    while (saved_ != stop) {
        saved_->apply(draft);
        pop();
    }
#if OPENXML_ENABLE_WORD
    // A valid mark always precedes the still-buffered appends.
    discard_paragraphs();
#endif
    return recorded;
}

auto HybridTxEngine::restore(Document& root) noexcept -> Expected<void> {
    if (!readable()) return quarantined;
    if (state_ == WriteState::Ready) return conflict;
    state_ = WriteState::Restoring;
#if OPENXML_ENABLE_WORD
    discard_paragraphs();
#endif
    while (saved_) pop();
    // A different published revision under exclusive ownership means that
    // rollback can no longer prove the identity of the original root.
    if (root.revision != base_) {
        state_ = WriteState::Quarantined;
        return quarantined;
    }
    state_ = WriteState::Ready;
    return {};
}

auto HybridTxEngine::prepare(Document& root, Document& draft, Cancel cancel, bool track_history) noexcept -> Expected<void> {
    if (state_ != WriteState::Editing) return conflict;
    ValidationReport report{};
    Expected<void> check{};
#if OPENXML_ENABLE_WORD
    check = flush_paragraphs(draft, cancel);
#endif
    if (check) {
        check = draft.parts_ && root.parts_
            ? draft.parts_->validate(report, cancel, &root.parts_->items)
            : draft.validate(report, cancel);
    }
#if OPENXML_ENABLE_SHEET
    if (check && !report.introduced && draft.pools_ != root.pools_)
        check = draft.prepare_pools(cancel);
#endif
    if (check && !report.introduced && draft.revision != base_)
        check = draft.prepare_changes(root, cancel, track_history);
    if (!check || report.introduced || !writable_ || root.revision != base_ || cancel.requested()) {
        if (auto restored = restore(root); !restored) return restored;
        if (!check) return check;
        if (!writable_) return read_only;
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        return std::unexpected(InternalError::Validation);
    }
    while (saved_) pop();
    prepared_ = draft.revision;
    state_ = WriteState::Pending;
    return {};
}

auto HybridTxEngine::start_publish(Document& root, Document& draft, uint64_t candidate) noexcept -> Expected<void> {
    if (state_ != WriteState::Pending || owner_ != candidate) return conflict;
    if (base_ != root.revision || !writable_ || prepared_ != draft.revision) {
        if (auto r = restore(root); !r) return r;
        if (!writable_) return read_only;
        return conflict;
    }
    state_ = WriteState::Publishing;
    return {};
}

void HybridTxEngine::finish_publish(Document& root, Document& draft) noexcept {
    if (prepared_ != base_) {
        draft.revision = base_ + 1;
        root.exchange(draft);
    }
    state_ = WriteState::Ready;
}

auto HybridTxEngine::publish(Document& root, Document& draft, uint64_t candidate) noexcept -> Expected<void> {
    if (auto r = start_publish(root, draft, candidate); !r) return r;
    finish_publish(root, draft);
    return {};
}
} // namespace ox
