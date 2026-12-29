#ifndef OPENXML_FEATURES_IROOTELEMENTFEATURE_HPP
#define OPENXML_FEATURES_IROOTELEMENTFEATURE_HPP

#include <memory>
#include <string_view>

#include "openxml/features/IFeature.hpp"

namespace openxml::core {
class OpenXmlElement;
}

namespace openxml::features {

/// Root element creation feature interface
///
/// Factory for creating root elements from qualified names (namespace + localName).
/// Corresponds to IRootElementFeature in C# SDK.
///
/// This is used by Parts to create their root element based on the
/// XML content type and qualified name discovered during loading.
///
/// @see IFeature
class IRootElementFeature : public IFeature {
   public:
    ~IRootElementFeature() override = default;

    /// Try to create a root element from a qualified name
    ///
    /// @param namespaceUri XML namespace URI
    /// @param localName XML local name
    /// @return Created element, or nullptr if the qualified name is not recognized
    [[nodiscard]] virtual std::unique_ptr<core::OpenXmlElement> TryCreate(
        std::string_view namespaceUri, std::string_view localName) = 0;

   protected:
    IRootElementFeature() = default;
};

}  // namespace openxml::features

#endif  // OPENXML_FEATURES_IROOTELEMENTFEATURE_HPP
