#include "PackageRoot.hpp"
#if OPENXML_ENABLE_SHEET
#include "SheetPools.hpp"
#endif

namespace ox {
// Each view is charged the storage it could keep alive on its own, even
// when several views refer to the same pages. Do not inflate ZIP frames.
uint64_t Document::retained_bytes() const noexcept {
    uint64_t bytes = grid_.retained_bytes();
    bytes += math_.retained_bytes();
    bytes += sheet_.retained_bytes();
#if OPENXML_ENABLE_SHEET
    if (pools_) bytes += pools_->retained_bytes();
#endif
    if (parts_) {
        bytes += sizeof(PackageRoot) + parts_->items.directory_bytes();
        bytes += parts_->changes.capacity() * sizeof(PartChange);
        bytes += parts_->payload_bytes;
        bytes += parts_->prior_digests.capacity() * sizeof(PackageRoot::PriorDigest);
    }
    return bytes;
}

auto ImmutableRenderSnapshot::pin(const Document& source, uint64_t root) noexcept -> Expected<void> {
    if (!root || root_ || &source.env != &image_.env) return std::unexpected(InternalError::InvalidArgument);
    const uint64_t bytes = source.retained_bytes();
    if (bytes > SIZE_MAX) return std::unexpected(InternalError::ViewPinBudget);
    if (bytes) {
        if (auto r = source.env.memory.charge(Budget::pinned_views, static_cast<std::size_t>(bytes)); !r) return r;
    }
    debit_ = static_cast<std::size_t>(bytes);
    root_ = root;
    image_.share_values(source);
    image_.parts_ = source.parts_;
    if (image_.parts_) image_.parts_->refs.fetch_add(1, std::memory_order_relaxed);
    return {};
}

void ImmutableRenderSnapshot::track(uint64_t id) noexcept {
    auto& env = image_.env;
    std::lock_guard lock(env.views_gate);
    id_ = id;
    link_ = &env.views;
    next_ = std::exchange(env.views, this);
    if (next_) next_->link_ = &next_;
}

ImmutableRenderSnapshot::~ImmutableRenderSnapshot() {
    auto& env = image_.env;
    if (id_) {
        std::lock_guard lock(env.views_gate);
        *link_ = next_;
        if (next_) next_->link_ = link_;
    }
    if (debit_) env.memory.refund(Budget::pinned_views, debit_);
}

auto EnvControlBlock::view_pins(uint64_t root, uint64_t revision) noexcept -> ViewPins {
    std::lock_guard lock(views_gate);
    ViewPins pins{};
    // Insertion order breaks ties. Token generations can come from
    // different thread-local batches and are not a clock.
    for (auto view = views; view; view = view->next_) {
        if (view->root_ != root) continue;
        if (!pins.count || view->image_.revision <= pins.oldest_revision) {
            pins.oldest_id = view->id_;
            pins.oldest_revision = view->image_.revision;
            pins.lag = revision - pins.oldest_revision;
        }
        ++pins.count;
    }
    return pins;
}

auto ImmutableRenderSnapshot::changes(uint64_t base) const noexcept -> ChangeSet {
    if (base == image_.revision) return {ChangeScope::None, {}};
    const auto* package = image_.parts_;
    if (!package || package->base != base || package->target != image_.revision)
        return {ChangeScope::Document, {}};
    return {package->scope, {package->changes.data(), package->changes.size()}};
}
} // namespace ox
