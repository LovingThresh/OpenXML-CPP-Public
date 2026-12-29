#ifndef OPENXML_FEATURES_ISAVEFEATURE_HPP
#define OPENXML_FEATURES_ISAVEFEATURE_HPP

#include <functional>

#include "openxml/features/IFeature.hpp"

namespace openxml::packaging {
class OpenXmlPartContainer;
}

namespace openxml::features {

/// Save feature interface
///
/// Provides pluggable save logic for packages and parts.
/// Corresponds to ISaveFeature in C# SDK.
///
/// Allows registering custom save handlers that are invoked during the
/// save process. This enables features to inject additional save logic
/// without modifying core classes.
///
/// @see IFeature
class ISaveFeature : public IFeature {
   public:
    ~ISaveFeature() override = default;

    /// Save the container
    ///
    /// @param container The package or part container to save
    virtual void Save(packaging::OpenXmlPartContainer& container) = 0;

    /// Register a save handler
    ///
    /// @param handler Function to be called during save
    virtual void Register(std::function<void(packaging::OpenXmlPartContainer&)> handler) = 0;

   protected:
    ISaveFeature() = default;
};

}  // namespace openxml::features

#endif  // OPENXML_FEATURES_ISAVEFEATURE_HPP
