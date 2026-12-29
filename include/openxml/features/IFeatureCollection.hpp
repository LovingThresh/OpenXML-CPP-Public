#ifndef OPENXML_FEATURES_IFEATURECOLLECTION_HPP
#define OPENXML_FEATURES_IFEATURECOLLECTION_HPP

#include <memory>
#include <stdexcept>
#include <typeinfo>
#include <typeindex>

#include "IFeature.hpp"

#include "openxml/export.hpp"

namespace openxml::features {

#ifdef OPENXML_PRIVATE_KERNEL
using FeatureType = const void*;
using FeatureKey = FeatureType;
template <class T>
inline constexpr unsigned char typeToken{};
template <class T>
constexpr auto TypeOf() noexcept -> FeatureType { return &typeToken<T>; }
#else
using FeatureType = const std::type_info&;
using FeatureKey = std::type_index;
template <class T>
auto TypeOf() noexcept -> FeatureType { return typeid(T); }
#endif

/// Feature collection interface
///
/// Container interface for managing a group of Features. Each OpenXmlElement,
/// OpenXmlPart, and OpenXmlPackage has a Feature collection for storing and
/// accessing various functionality.
///
/// Feature collections support inheritance: child collections can access Features
/// from parent collections. This allows Features set at the Package level to be
/// inherited by all Parts and Elements.
///
/// Inheritance chain example:
/// ```
/// Package.Features
///     └── Part.Features (inherits from Package)
///             └── Element.Features (inherits from Part)
/// ```
///
/// @example
/// ```cpp
/// // Get Feature
/// auto* metadata = element.Features().Get<IElementMetadata>();
/// if (metadata) {
///     // Use metadata
/// }
///
/// // Get required Feature (throws exception if not exists)
/// auto& metadata = element.Features().GetRequired<IElementMetadata>();
///
/// // Set Feature
/// element.Features().Set(std::make_unique<MyFeature>());
/// ```
///
/// @see IFeature
/// @see FeatureCollection
class OPENXML_API IFeatureCollection {
   public:
    virtual ~IFeatureCollection() = default;

    /// Get Feature of specified type
    ///
    /// @tparam TFeature Feature type, must inherit from IFeature
    /// @return Feature pointer, returns nullptr if not exists
    template <typename TFeature>
    TFeature* Get() const {
        static_assert(std::is_base_of_v<IFeature, TFeature>, "TFeature must derive from IFeature");
        return static_cast<TFeature*>(GetFeature(TypeOf<TFeature>()));
    }

#ifndef OPENXML_PRIVATE_KERNEL
    /// Get required Feature
    ///
    /// @tparam TFeature Feature type, must inherit from IFeature
    /// @return Feature reference
    /// @throws std::runtime_error if Feature does not exist
    template <typename TFeature>
    TFeature& GetRequired() const {
        auto* feature = Get<TFeature>();
        if (!feature) {
            throw std::runtime_error(std::string("Required feature not found: ") + TypeOf<TFeature>().name());
        }
        return *feature;
    }

#endif
    /// Set Feature
    ///
    /// If a Feature of the same type already exists, it will be replaced.
    ///
    /// @tparam TFeature Feature type, must inherit from IFeature
    /// @param feature Ownership of Feature instance
    template <typename TFeature>
    void Set(std::unique_ptr<TFeature> feature) {
        static_assert(std::is_base_of_v<IFeature, TFeature>, "TFeature must derive from IFeature");
        SetFeature(TypeOf<TFeature>(), std::move(feature));
    }

    /// Set Feature (specifying interface type)
    ///
    /// Allows registering concrete implementation using interface type.
    /// Example: `Set<IElementMetadata>(std::make_unique<ElementMetadataFeature>(...))`
    ///
    /// @tparam TService Interface type (key used for lookup)
    /// @tparam TImplementation Concrete implementation type
    /// @param feature Ownership of Feature instance
    template <typename TService, typename TImplementation>
    void Set(std::unique_ptr<TImplementation> feature) {
        static_assert(std::is_base_of_v<IFeature, TService>, "TService must derive from IFeature");
        static_assert(std::is_base_of_v<TService, TImplementation>, "TImplementation must derive from TService");
        SetFeature(TypeOf<TService>(), std::move(feature));
    }

    /// Check if Feature of specified type exists
    ///
    /// @tparam TFeature Feature type
    /// @return Returns true if exists
    template <typename TFeature>
    bool Has() const {
        return Get<TFeature>() != nullptr;
    }

    /// Get parent Feature collection
    ///
    /// @return Parent collection pointer, returns nullptr if no parent
    [[nodiscard]] virtual IFeatureCollection* GetParent() const = 0;

    /// Set parent Feature collection
    ///
    /// @param parent Parent collection pointer (non-owning)
    virtual void SetParent(IFeatureCollection* parent) = 0;

    /// Get Feature by type info (used for parent collection inheritance lookup)
    ///
    /// @param type Feature type information
    /// @return Feature pointer, returns nullptr if not exists
    [[nodiscard]] virtual IFeature* GetFeatureByType(FeatureType type) const = 0;

   protected:
    /// Internal implementation for getting Feature
    ///
    /// @param type Feature type information
    /// @return Feature pointer, returns nullptr if not exists
    [[nodiscard]] virtual IFeature* GetFeature(FeatureType type) const = 0;

    /// Internal implementation for setting Feature
    ///
    /// @param type Feature type information
    /// @param feature Feature instance
    virtual void SetFeature(FeatureType type, std::unique_ptr<IFeature> feature) = 0;
};

}  // namespace openxml::features

#endif  // OPENXML_FEATURES_IFEATURECOLLECTION_HPP
