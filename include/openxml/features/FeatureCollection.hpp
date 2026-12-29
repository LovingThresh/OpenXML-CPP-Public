#ifndef OPENXML_FEATURES_FEATURECOLLECTION_HPP
#define OPENXML_FEATURES_FEATURECOLLECTION_HPP

#include <memory>
#include <typeindex>
#include <unordered_map>

#include "IFeatureCollection.hpp"

namespace openxml::features {

/// Default implementation of Feature collection
///
/// Uses std::unordered_map to store Features, supports parent collection inheritance.
/// When looking up Features, first searches in local collection, then searches
/// upward in parent collection if not found.
///
/// Memory management:
/// - Local Features are owned by the collection (unique_ptr)
/// - Parent collection is non-owning pointer, lifecycle managed externally
///
/// @example
/// ```cpp
/// // Create standalone collection
/// FeatureCollection features;
/// features.Set(std::make_unique<MyFeature>());
///
/// // Create child collection with parent
/// FeatureCollection childFeatures(&parentFeatures);
/// // Child collection can access Features in parent collection
/// auto* feature = childFeatures.Get<MyFeature>();
/// ```
class FeatureCollection : public IFeatureCollection {
   public:
    /// Default constructor
    FeatureCollection() = default;

    /// Constructor with parent collection
    ///
    /// @param parent Parent collection pointer (non-owning)
    explicit FeatureCollection(IFeatureCollection* parent) : parent_(parent) {}

    // Disallow copying
    FeatureCollection(const FeatureCollection&) = delete;
    FeatureCollection& operator=(const FeatureCollection&) = delete;

    // Allow moving
    FeatureCollection(FeatureCollection&&) = default;
    FeatureCollection& operator=(FeatureCollection&&) = default;

    ~FeatureCollection() override = default;

    /// Get parent collection
    [[nodiscard]] IFeatureCollection* GetParent() const override { return parent_; }

    /// Set parent collection
    void SetParent(IFeatureCollection* parent) override { parent_ = parent; }

    /// Get local Feature count (excluding inherited from parent collection)
    [[nodiscard]] size_t Size() const { return features_.size(); }

    /// Check if local collection is empty
    [[nodiscard]] bool Empty() const { return features_.empty(); }

    /// Clear local Features
    void Clear() { features_.clear(); }

    /// Get Feature by type info (public interface, for parent collection inheritance lookup)
    [[nodiscard]] IFeature* GetFeatureByType(FeatureType type) const override { return GetFeature(type); }

   protected:
    /// Get Feature
    ///
    /// Search order: local collection → parent collection (recursive upward)
    [[nodiscard]] IFeature* GetFeature(FeatureType type) const override {
        // 1. Search locally first
        auto it = features_.find(FeatureKey(type));
        if (it != features_.end()) {
            return it->second.get();
        }

        // 2. Search upward in parent collection
        if (parent_) {
            return parent_->GetFeatureByType(type);
        }

        return nullptr;
    }

    /// Set Feature (only in local collection)
    void SetFeature(FeatureType type, std::unique_ptr<IFeature> feature) override {
        features_[FeatureKey(type)] = std::move(feature);
    }

   private:
    /// Feature storage
    std::unordered_map<FeatureKey, std::unique_ptr<IFeature>> features_;

    /// Parent collection (non-owning)
    IFeatureCollection* parent_ = nullptr;
};

}  // namespace openxml::features

#endif  // OPENXML_FEATURES_FEATURECOLLECTION_HPP
