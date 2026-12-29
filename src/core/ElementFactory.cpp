#include "openxml/core/ElementFactory.hpp"
#include "openxml/core/OpenXmlElement.hpp"
#include "openxml/internal/SchemaRegistry.hpp"
#include <algorithm>
#include <pugixml.hpp>

namespace openxml::core {
namespace {
using Element = std::unique_ptr<OpenXmlElement>;
using Text = std::string_view;
using SchemaKey = std::pair<Text, Text>;
constinit std::span<const SchemaEntry> schemas;

auto lookup(Text local, Text uri) -> std::span<const SchemaEntry> {
#ifndef OPENXML_PRIVATE_KERNEL
    // C++ compatibility clients do not own an environment.
    if (!EnsureSchemas()) return {};
#endif
    auto range = std::ranges::equal_range(schemas, SchemaKey{uri, local}, {},
                                           [](const SchemaEntry& e) { return SchemaKey{e.uri, e.local}; });
    return {range.begin(), range.end()};
}

// A parent descriptor is an exact type identity, even when several parents
// share the same QName. Filter by its content model before comparing attributes.
template<class Match>
auto choose(std::span<const SchemaEntry> entries, const OpenXmlElement* parent, Match match,
            const std::vector<Text>* allowed = nullptr) -> Element {
    if (entries.empty()) return {};
    const auto children = parent ? parent->GetMetadata().validChildren : std::span<const metadata::TypedQName>{};
    auto matches = [&](const auto& t) {
        return t.elementName_.localName_ == entries.front().local &&
               (t.elementName_.namespaceUri_.empty() || t.elementName_.namespaceUri_ == entries.front().uri);
    };
    const bool constrained = std::ranges::any_of(children, matches);
    Element best;
    size_t bestHits = 0, bestScore = 0;
    for (auto& entry : entries) {
        auto candidate = entry.maker();
        if (!candidate) continue;
        const auto& meta = candidate->GetMetadata();
        const auto type = meta.typeName.typeName_;
        if (allowed && std::ranges::find(*allowed, type) == allowed->end()) continue;
        if (constrained && !std::ranges::any_of(children, [&](const auto& t) {
                return matches(t) && t.typeName_ == type;
            })) continue;
        size_t hits = 0;
        for (const auto& a : meta.validAttributes) hits += match(a.name_.localName_);
        const bool composite = meta.category == metadata::ElementCategory::Composite ||
                               meta.category == metadata::ElementCategory::PartRoot;
        const auto score = composite ? 2 * (meta.validAttributes.size()+meta.validChildren.size()+1) +
                                      (meta.category == metadata::ElementCategory::PartRoot) : 0;
        if (!best || hits > bestHits || (hits == bestHits && score >= bestScore)) {
            best = std::move(candidate);
            bestHits = hits;
            bestScore = score;
        }
    }
    return best;
}
} // namespace

auto InstallSchemas(std::span<const SchemaEntry> entries) -> bool {
    if (entries.empty() || !std::ranges::is_sorted(entries, {}, [](auto& e) { return SchemaKey{e.uri, e.local}; }))
        return false;
    for (auto& e : entries) if (!e.maker || e.local.empty() || e.uri.empty()) return false;
    schemas = entries;
    return true;
}

auto ElementFactory::Register(Text local, Text uri, FactoryFunction maker) -> bool {
    if (!maker || local.empty() || uri.empty()) return false;
    GetRegistry()[Key{std::string(uri), std::string(local)}].push_back(std::move(maker));
    return true;
}

auto ElementFactory::CreateElement(Text local, Text uri) -> Element {
    auto entries = lookup(local, uri);
    const auto& custom = GetRegistry();
    auto it = custom.find(Key::LookupKey{uri, local});
    if (it != custom.end()) return it->second.back()();
    return entries.empty() ? nullptr : entries.back().maker();
}

auto ElementFactory::CreateElement(Text local, Text uri, const std::map<std::string, std::string>& attrs) -> Element {
    auto entries = lookup(local, uri);
    if (entries.empty()) return CreateElement(local, uri);
    return choose(entries, nullptr, [&](Text name) {
        return std::ranges::any_of(attrs, [&](const auto& a) {
            Text key = a.first;
            return key.substr(key.rfind(':')+1) == name;
        });
    });
}

auto ResolveChild(Text local, Text uri, const OpenXmlElement* parent, const void* node) -> Element {
    auto entries = lookup(local, uri);
    if (entries.empty()) return ElementFactory::CreateElement(local, uri);
    if (entries.size() == 1 && !parent) return entries.front().maker();
    return choose(entries, parent, [&](Text name) {
        if (!node) return false;
        for (auto attr : static_cast<const pugi::xml_node*>(node)->attributes()) {
            Text key = attr.name();
            if (!key.starts_with("xmlns") && key.substr(key.rfind(':')+1) == name) return true;
        }
        return false;
    });
}

auto ElementFactory::CreateElement(Text local, Text uri, const void* node) -> Element {
    return ResolveChild(local, uri, nullptr, node);
}
auto ElementFactory::CreateElementForParent(Text local, Text uri, const std::vector<Text>& types) -> Element {
    return choose(lookup(local, uri), nullptr, [](Text) { return false; }, &types);
}
auto ElementFactory::IsRegistered(Text local, Text uri) -> bool {
    return !lookup(local, uri).empty() || GetRegistry().contains(Key::LookupKey{uri, local});
}
auto ElementFactory::GetRegisteredElements() -> std::vector<std::pair<std::string, std::string>> {
#ifndef OPENXML_PRIVATE_KERNEL
    if (!EnsureSchemas()) return {};
#endif
    std::vector<std::pair<std::string, std::string>> result;
    for (auto& e : schemas) {
        if (result.empty() || result.back().first != e.uri || result.back().second != e.local)
            result.emplace_back(e.uri, e.local);
    }
    for (const auto& [k, _] : GetRegistry()) if (lookup(k.local_name, k.namespace_uri).empty())
        result.emplace_back(k.namespace_uri, k.local_name);
    return result;
}
auto ElementFactory::GetRegistry() -> std::unordered_map<Key, std::vector<FactoryFunction>, KeyHash, KeyEqual>& {
    static std::unordered_map<Key, std::vector<FactoryFunction>, KeyHash, KeyEqual> registry;
    return registry;
}
} // namespace openxml::core
