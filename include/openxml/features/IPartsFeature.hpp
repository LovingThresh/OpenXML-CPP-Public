#ifndef OPENXML_FEATURES_IPARTSFEATURE_HPP
#define OPENXML_FEATURES_IPARTSFEATURE_HPP

#include <string_view>

#include "openxml/features/IFeature.hpp"

namespace openxml::packaging {
class OpenXmlPart;
}

namespace openxml::features {

/// Parts collection management feature interface
///
/// Manages part storage and lookup by URI within a package.
/// Corresponds to IPartsFeature in C# SDK.
///
/// @see IFeature
class IPartsFeature : public IFeature {
   public:
    ~IPartsFeature() override = default;

    /// Try to get a part by URI
    ///
    /// @param uri Part URI (e.g., "/word/document.xml")
    /// @return Pointer to the part, or nullptr if not found
    [[nodiscard]] virtual packaging::OpenXmlPart* TryGetPart(std::string_view uri) = 0;

    /// Add a part to the collection
    ///
    /// @param uri Part URI
    /// @param part Pointer to the part (ownership not transferred)
    virtual void Add(std::string_view uri, packaging::OpenXmlPart* part) = 0;

    /// Check if a part exists at the given URI
    ///
    /// @param uri Part URI
    /// @return true if a part exists at the URI
    [[nodiscard]] virtual bool Contains(std::string_view uri) const = 0;

   protected:
    IPartsFeature() = default;
};

}  // namespace openxml::features

#endif  // OPENXML_FEATURES_IPARTSFEATURE_HPP
