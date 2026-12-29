#include "ox/Engine.hpp"
#include "tx/PackageRoot.hpp"
#include <algorithm>

namespace ox {

auto part_digest(BlobStore& store, const opc::Part& entry, Cancel token) noexcept -> Expected<Sha256Hex> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (const auto* rc = std::get_if<opc::RawCompressed>(&entry.content); rc && rc->cache) {
        Blob plain{};
        {
            auto* slot = rc->cache.get();
            std::lock_guard lock(slot->gate);
            if (slot->ordinal == rc->ordinal) plain = slot->plain;
        }
        if (plain) return sha256(plain.bytes());
    }
    auto blob = entry.materialize_unindexed(store, token);
    if (!blob) return std::unexpected(blob.error());
    return sha256(blob->bytes());
}

static auto package_digest(Environment& env, const PackageRoot& root, bool previous, Cancel token) noexcept
    -> Expected<Sha256Hex> {
    struct Entry { const opc::Part* part; const Sha256Hex* prior; };
    const std::size_t count = previous ? root.base_count : root.items.size();
    Vec<Entry> order(env.memory, Budget::staging);
    if (auto r = order.reserve(count); !r) return std::unexpected(r.error());
    std::size_t prior = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const Sha256Hex* saved = nullptr;
        if (previous && prior < root.prior_digests.size() && root.prior_digests[prior].index == i)
            saved = &root.prior_digests[prior++].digest;
        if (auto r = order.push({&root.items[i], saved}); !r) return std::unexpected(r.error());
    }
    if (count > 1) {
        std::sort(order.data(), order.data() + order.size(), [](const Entry& a, const Entry& b) noexcept {
            return a.part->key.text() < b.part->key.text();
        });
    }
    String manifest(env.memory, Budget::staging);
    for (std::size_t i = 0; i < order.size(); ++i) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& entry = *order[i].part;
        Sha256Hex digest{};
        if (order[i].prior) {
            digest = *order[i].prior;
        } else {
            auto part = part_digest(env.blobs, entry, token);
            if (!part) return std::unexpected(part.error());
            digest = *part;
        }
        const Text key = entry.key.text();
        if (auto r = manifest.append(key.data(), key.size()); !r) return std::unexpected(r.error());
        if (auto r = manifest.push(':'); !r) return std::unexpected(r.error());
        if (auto r = manifest.append(digest.data(), digest.size()); !r) return std::unexpected(r.error());
        if (auto r = manifest.push('\n'); !r) return std::unexpected(r.error());
    }
    return sha256({reinterpret_cast<const std::byte*>(manifest.data()), manifest.size()});
}

auto Document::canonical_range_sha256(Text target_part_uri, Cancel token) const noexcept -> Expected<Sha256Hex> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (!target_part_uri.empty()) {
        if (!parts_) return std::unexpected(InternalError::InvalidArgument);
        auto blob = part(target_part_uri, token);
        if (!blob) return std::unexpected(blob.error());
        return sha256(blob->bytes());
    }
    if (fragment) {
        if (!parts_) return std::unexpected(InternalError::InvalidArgument);
        auto blob = part("word/document.xml", token);
        if (!blob) return std::unexpected(blob.error());
        return sha256(blob->bytes());
    }
    if (parts_) {
        // ABI callers use published revisions (a claimed document or a pinned
        // snapshot). A root can be immutable with only one reference.
        {
            std::lock_guard lock(parts_->self_sha_gate);
            if (parts_->has_self_canonical_sha256 && parts_->self_sha_revision == revision)
                return parts_->self_canonical_sha256;
        }
        auto result = package_digest(env, *parts_, false, token);
        if (!result) return std::unexpected(result.error());
        std::lock_guard lock(parts_->self_sha_gate);
        parts_->self_sha_revision = revision;
        parts_->self_canonical_sha256 = *result;
        parts_->has_self_canonical_sha256 = true;
        return result;
    }
    uint64_t required = 0;
    if (auto r = snapshot(nullptr, 0, required); !r) return std::unexpected(r.error());
    if (required > SIZE_MAX) return std::unexpected(InternalError::BudgetExceeded);
    String xml(env.memory, Budget::staging);
    if (required) {
        auto buf = xml.append_uninitialized(static_cast<std::size_t>(required));
        if (!buf) return std::unexpected(buf.error());
        uint64_t written = 0;
        if (auto r = snapshot(*buf, static_cast<std::size_t>(required), written); !r)
            return std::unexpected(r.error());
        return sha256({reinterpret_cast<const std::byte*>(*buf), static_cast<std::size_t>(written)});
    }
    return sha256({});
}

auto Document::base_canonical_sha256(uint64_t base_revision, Sha256Hex& out, Cancel token) const noexcept
    -> Expected<bool> {
    if (!parts_ || parts_->base != base_revision || parts_->target != revision) return false;
    {
        std::lock_guard lock(parts_->self_sha_gate);
        if (parts_->has_base_canonical_sha256) {
            out = parts_->base_canonical_sha256;
            return true;
        }
    }
    if (!parts_->base_count) return false;
    auto result = package_digest(env, *parts_, true, token);
    if (!result) return std::unexpected(result.error());
    std::lock_guard lock(parts_->self_sha_gate);
    parts_->base_canonical_sha256 = out = *result;
    parts_->has_base_canonical_sha256 = true;
    return true;
}

} // namespace ox
