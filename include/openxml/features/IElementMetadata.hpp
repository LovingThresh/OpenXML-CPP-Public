#ifndef OPENXML_FEATURES_IELEMENTMETADATA_HPP
#define OPENXML_FEATURES_IELEMENTMETADATA_HPP

#include <openxml/metadata/ElementMetadata.hpp>

#include "IFeature.hpp"

namespace openxml::features {

/// Element metadata Feature interface
///
/// Provides access to element Schema metadata.
/// Obtained through Feature system, allows querying element type information at runtime.
///
/// @example
/// ```cpp
/// auto* metadataFeature = element.Features().Get<IElementMetadata>();
/// if (metadataFeature) {
///     const auto& metadata = metadataFeature->GetMetadata();
///     // Use metadata...
/// }
/// ```
class IElementMetadata : public IFeature {
   public:
    ~IElementMetadata() override = default;

    /// Get element metadata
    [[nodiscard]] virtual const metadata::ElementMetadata& GetMetadata() const = 0;

   protected:
    IElementMetadata() = default;
};

/// Default implementation of element metadata Feature
///
/// Holds a reference to static ElementMetadata.
class ElementMetadataFeature : public IElementMetadata {
   public:
    /// Constructor
    ///
    /// @param metadata Reference to element metadata (must be static storage)
    explicit ElementMetadataFeature(const metadata::ElementMetadata& metadata) : metadata_(metadata) {}

    /// Get element metadata
    [[nodiscard]] const metadata::ElementMetadata& GetMetadata() const override { return metadata_; }

   private:
    const metadata::ElementMetadata& metadata_;
};

}  // namespace openxml::features

#endif  // OPENXML_FEATURES_IELEMENTMETADATA_HPP
