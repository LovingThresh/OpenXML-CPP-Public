#include "XmlText.hpp"

#include <cstring>

namespace ox::opc {
namespace {
struct Default { Blob extension, type; };

auto hash_ascii_ci(Text s) noexcept -> std::uint64_t {
    std::uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c + 32);
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}
}

// Resolve overrides first, then defaults. When reconstructing a preserved
// manifest, a conflicting pkg:contentType must not reinterpret a binary part.
auto Parts::bind_types(Cancel cancel) noexcept -> Expected<void> {
    auto idx = find(types_name);
    if (!idx) return std::unexpected(idx.error() == InternalError::Stale
                                    ? InternalError::MalformedArchive : idx.error());
    auto data = items[*idx].materialize(store, cancel);
    if (!data) return std::unexpected(data.error());
    Vec<Default> defaults(store.memory, Budget::staging);
    Vec<std::uint32_t> default_buckets(store.memory, Budget::staging); // 1-based index into defaults, 0 = empty
    Vec<Blob> overrides(store.memory, Budget::staging);
    if (!overrides.reserve(items.size())) return exceeded;
    for (std::size_t i = 0; i < items.size(); ++i) (void)overrides.push({});
    auto grow_defaults = [&]() noexcept -> Expected<void> {
        const std::size_t next_cap = default_buckets.size() == 0 ? 32u : default_buckets.size() * 2u;
        Vec<std::uint32_t> next(store.memory, Budget::staging);
        if (!next.append_uninitialized(next_cap)) return exceeded;
        std::memset(next.data(), 0, next_cap * sizeof(std::uint32_t));
        const std::size_t mask = next_cap - 1u;
        for (std::size_t i = 0; i < defaults.size(); ++i) {
            std::size_t slot = static_cast<std::size_t>(hash_ascii_ci(defaults[i].extension.text())) & mask;
            while (next[slot] != 0) slot = (slot + 1u) & mask;
            next[slot] = static_cast<std::uint32_t>(i + 1u);
        }
        default_buckets = std::move(next);
        return {};
    };
    XmlPull pull;
    if (auto r = pull.open(store.memory, data->text(), {.cancel=cancel}); !r) return r;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Event::Kind::Finished) break;
        if (e->kind == Event::Kind::Text && e->bytes.find_first_not_of(whitespace) != Text::npos) return invalid_xml;
        if (e->kind != Event::Kind::Start) continue;
        if (e->ns() != types_ns || e->depth > 2) return invalid_xml;
        if (e->depth == 1) {
            if (e->local() != "Types") return invalid_xml;
            continue;
        }
        auto mime = e->attr("ContentType");
        if ((!xml_type(mime) && !binary_type(mime)) || mime.find_first_of(whitespace) != Text::npos) return invalid_xml;
        auto type = store.copy(mime);
        if (!type) return std::unexpected(type.error());
        if (e->local() == "Default") {
            auto ext = e->attr("Extension");
            if (ext.empty() || ext.size() > 255 || defaults.size() >= 1024) return unsafe;
            if ((defaults.size() + 1u) * 2u > default_buckets.size()) {
                if (auto r = grow_defaults(); !r) return r;
            }
            const std::size_t mask = default_buckets.size() - 1u;
            std::size_t slot = static_cast<std::size_t>(hash_ascii_ci(ext)) & mask;
            while (default_buckets[slot] != 0) {
                if (equal_ascii(ext, defaults[default_buckets[slot] - 1u].extension.text())) return invalid_xml;
                slot = (slot + 1u) & mask;
            }
            auto key = store.copy(ext);
            if (!key || !defaults.push({*key, *type})) return exceeded;
            default_buckets[slot] = static_cast<std::uint32_t>(defaults.size());
        } else if (e->local() == "Override") {
            auto name = e->attr("PartName");
            if (!name.starts_with('/')) return invalid_xml;
            auto i = find(name);
            if (!i) return i.error() == InternalError::Stale ? invalid_xml : std::unexpected(i.error());
            if (*i == *idx || overrides[*i]) return invalid_xml;
            overrides[*i] = *type;
        } else return invalid_xml;
    }
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i == *idx) continue;
        auto key = items[i].key.text();
        const auto slash = key.rfind('/');
        const auto leaf = (slash == Text::npos) ? key : key.substr(slash + 1u);
        const auto dot = leaf.rfind('.');
        if (!overrides[i] && dot != Text::npos && dot + 1u < leaf.size() && default_buckets.size() > 0) {
            const auto ext = leaf.substr(dot + 1u);
            const std::size_t mask = default_buckets.size() - 1u;
            std::size_t slot = static_cast<std::size_t>(hash_ascii_ci(ext)) & mask;
            while (default_buckets[slot] != 0) {
                const auto& def = defaults[default_buckets[slot] - 1u];
                if (equal_ascii(def.extension.text(), ext)) {
                    overrides[i] = def.type;
                    break;
                }
                slot = (slot + 1u) & mask;
            }
        }
        if (!overrides[i] || (items[i].type && items[i].type.text() != overrides[i].text())) return invalid_xml;
    }
    for (std::size_t i = 0; i < items.size(); ++i) {
        auto slot = items.edit(i);
        if (!slot) return std::unexpected(slot.error());
        (*slot)->type = std::move(overrides[i]);
    }
    return {};
}
} // namespace ox::opc
