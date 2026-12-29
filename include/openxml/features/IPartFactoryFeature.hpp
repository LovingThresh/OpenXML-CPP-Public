#ifndef OPENXML_FEATURES_IPARTFACTORYFEATURE_HPP
#define OPENXML_FEATURES_IPARTFACTORYFEATURE_HPP

#include <memory>
#include <string_view>

#include "openxml/features/IFeature.hpp"

namespace openxml::packaging {
class OpenXmlPart;
}

namespace openxml::features {

/// Part factory feature interface
///
/// Creates Part instances by relationship type.
/// Corresponds to IPartFactoryFeature in C# SDK.
///
/// @example
/// ```cpp
/// auto* factory = features.Get<IPartFactoryFeature>();
/// if (factory) {
///     auto part = factory->Create(
///         "http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles");
///     if (part) {
///         // Use the part...
///     }
/// }
/// ```
///
/// @see IFeature
class IPartFactoryFeature : public IFeature {
   public:
    ~IPartFactoryFeature() override = default;

    /// Create a Part by relationship type
    ///
    /// @param relationshipType The relationship type URI
    /// @return New Part instance, or nullptr if the type is not recognized
    [[nodiscard]] virtual std::unique_ptr<packaging::OpenXmlPart> Create(
        std::string_view relationshipType) = 0;

   protected:
    IPartFactoryFeature() = default;
};

}  // namespace openxml::features

#endif  // OPENXML_FEATURES_IPARTFACTORYFEATURE_HPP
