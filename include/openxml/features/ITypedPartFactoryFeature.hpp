#ifndef OPENXML_FEATURES_ITYPEDPARTFACTORYFEATURE_HPP
#define OPENXML_FEATURES_ITYPEDPARTFACTORYFEATURE_HPP

#include <memory>
#include <string_view>

#include "openxml/features/IFeature.hpp"

namespace openxml::packaging {
class OpenXmlPart;
}

namespace openxml::features {

/// Typed part factory feature interface
///
/// Creates Part instances by content type (as opposed to relationship type).
/// This complements IPartFactoryFeature by providing an alternative lookup key.
///
/// @see IPartFactoryFeature
/// @see IFeature
class ITypedPartFactoryFeature : public IFeature {
   public:
    ~ITypedPartFactoryFeature() override = default;

    /// Create a Part by content type
    ///
    /// @param contentType The MIME content type string
    /// @return New Part instance, or nullptr if the type is not recognized
    [[nodiscard]] virtual std::unique_ptr<packaging::OpenXmlPart> Create(
        std::string_view contentType) = 0;

   protected:
    ITypedPartFactoryFeature() = default;
};

}  // namespace openxml::features

#endif  // OPENXML_FEATURES_ITYPEDPARTFACTORYFEATURE_HPP
