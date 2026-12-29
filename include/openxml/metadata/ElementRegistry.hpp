#ifndef OPENXML_METADATA_ELEMENTREGISTRY_HPP
#define OPENXML_METADATA_ELEMENTREGISTRY_HPP

#include <expected>
#include <memory>
#include <string_view>

#include "openxml/export.hpp"

#include "ElementTypeInfo.hpp"
#include "MetadataError.hpp"

namespace openxml::core {
class OpenXmlElement;
}  // namespace openxml::core

namespace openxml::metadata {

/// Runtime registry for looking up element metadata and constructing typed
/// OpenXML elements by XML qualified name `(localName, namespaceUri)`.
class ElementRegistry {
   public:
    /// Look up element type metadata by `(localName, namespaceUri)`.
    /// Returns `MetadataErrorCode::UnknownElement` when not registered.
    [[nodiscard]] OPENXML_API static auto FindByQualifiedName(std::string_view localName, std::string_view namespaceUri)
        -> std::expected<const ElementTypeInfo*, MetadataError>;

    /// Construct a strongly-typed element instance for `(localName, namespaceUri)`.
    /// Backed by `openxml::core::ElementFactory`.
    [[nodiscard]] OPENXML_API static auto CreateElement(std::string_view localName, std::string_view namespaceUri)
        -> std::expected<std::unique_ptr<core::OpenXmlElement>, MetadataError>;

    /// Check whether `(localName, namespaceUri)` is registered in the element factory.
    [[nodiscard]] OPENXML_API static auto IsRegistered(std::string_view localName, std::string_view namespaceUri)
        -> bool;
};

}  // namespace openxml::metadata

namespace openxml::core {
using openxml::metadata::ElementRegistry;
}  // namespace openxml::core

#endif  // OPENXML_METADATA_ELEMENTREGISTRY_HPP
