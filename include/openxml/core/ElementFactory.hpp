#ifndef OPENXML_CORE_ELEMENTFACTORY_HPP
#define OPENXML_CORE_ELEMENTFACTORY_HPP

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "openxml/export.hpp"

namespace openxml::core {

class OpenXmlElement;

/// Element factory - Dynamically create element instances based on XML tag names
///
/// ElementFactory is a singleton registry used to create corresponding C++ element
/// class instances based on XML's (namespace, localName).
///
/// Explicit assembly runs once on first use or when the environment opens.
class OPENXML_API ElementFactory {
   public:
    /// Factory function type: No parameters, returns element smart pointer
    using FactoryFunction = std::function<std::unique_ptr<OpenXmlElement>()>;

    /// Register element type with factory
    ///
    /// @param localName Element local name (e.g., "p", "document")
    /// @param namespaceUri Namespace URI
    /// @param factory Factory function to create element
    /// @return True when the factory was added
    [[nodiscard]] static auto Register(std::string_view localName, std::string_view namespaceUri,
                                       FactoryFunction factory) -> bool;

    /// Create element instance based on (namespace, localName)
    ///
    /// @param localName Element local name
    /// @param namespaceUri Namespace URI
    /// @return Created element, or nullptr if not registered
    [[nodiscard]] static auto CreateElement(std::string_view localName, std::string_view namespaceUri)
        -> std::unique_ptr<OpenXmlElement>;

    /// Create element instance with attribute-based disambiguation
    ///
    /// When multiple elements share the same {localName, namespace}, this method
    /// tries each registered factory and checks if the created element's metadata
    /// matches the provided attributes. Used for cases like SheetData vs ExternalSheetData.
    ///
    /// @param localName Element local name
    /// @param namespaceUri Namespace URI
    /// @param attributes Attribute map from XML node
    /// @return Created element, or nullptr if not registered
    [[nodiscard]] static auto CreateElement(std::string_view localName, std::string_view namespaceUri,
                                           const std::map<std::string, std::string>& attributes)
        -> std::unique_ptr<OpenXmlElement>;

    /// Create element instance based on parent's valid children (context-aware)
    ///
    /// This is the ROOT SOLUTION for element type disambiguation. When multiple elements
    /// share the same {localName, namespace}, this method uses the parent element's
    /// validChildren to select the correct type (e.g., Cell vs CalculationCell).
    ///
    /// @param localName Element local name
    /// @param namespaceUri Namespace URI
    /// @param validTypes List of valid type names from parent's validChildren
    /// @return Created element matching one of the valid types, or nullptr if none match
    [[nodiscard]] static auto CreateElementForParent(std::string_view localName, std::string_view namespaceUri,
                                                     const std::vector<std::string_view>& validTypes)
        -> std::unique_ptr<OpenXmlElement>;

    /// Create element with node-backed attribute disambiguation.
    ///
    /// Performs a single registry lookup, returning immediately for the common
    /// single-factory QName. When multiple factories share a QName, attributes
    /// are inspected directly from `node` without materializing a map.
    /// `node` must point to a `const pugi::xml_node`; void* keeps pugixml out of
    /// this public header.
    [[nodiscard]] static auto CreateElement(std::string_view localName, std::string_view namespaceUri,
                                            const void* node) -> std::unique_ptr<OpenXmlElement>;

    /// Check if element type is registered
    ///
    /// @param localName Element local name
    /// @param namespaceUri Namespace URI
    /// @return true if registered
    [[nodiscard]] static auto IsRegistered(std::string_view localName, std::string_view namespaceUri) -> bool;

    /// Get all registered element types (for debugging)
    ///
    /// @return All registered (namespace, localName) pairs
    [[nodiscard]] static auto GetRegisteredElements() -> std::vector<std::pair<std::string, std::string>>;

   private:
    /// Key type: (namespaceUri, localName)
    struct Key {
        std::string namespace_uri;
        std::string local_name;

        auto operator==(const Key& other) const -> bool {
            return namespace_uri == other.namespace_uri && local_name == other.local_name;
        }

        /// Transparent lookup key (string_view pair) for heterogeneous find:
        /// avoids constructing temporary std::strings on every lookup.
        struct LookupKey {
            std::string_view namespace_uri;
            std::string_view local_name;

            auto operator==(const Key& other) const -> bool {
                return namespace_uri == other.namespace_uri && local_name == other.local_name;
            }
        };
    };

    /// Hash function for key (supports both Key and LookupKey).
    struct KeyHash {
        using is_transparent = void;  // enables heterogeneous lookup
        auto operator()(const Key& key) const -> size_t {
            return std::hash<std::string>{}(key.namespace_uri) ^ (std::hash<std::string>{}(key.local_name) << 1);
        }
        auto operator()(const Key::LookupKey& key) const -> size_t {
            return std::hash<std::string_view>{}(key.namespace_uri) ^
                   (std::hash<std::string_view>{}(key.local_name) << 1);
        }
    };

    /// Equality for heterogeneous lookup: compares a LookupKey (string_view
    /// pair) against a stored Key without allocating.
    struct KeyEqual {
        using is_transparent = void;  // enables heterogeneous lookup
        auto operator()(const Key& a, const Key& b) const -> bool {
            return a.namespace_uri == b.namespace_uri && a.local_name == b.local_name;
        }
        auto operator()(const Key& a, const Key::LookupKey& b) const -> bool {
            return a.namespace_uri == b.namespace_uri && a.local_name == b.local_name;
        }
        auto operator()(const Key::LookupKey& a, const Key& b) const -> bool {
            return a.namespace_uri == b.namespace_uri && a.local_name == b.local_name;
        }
    };

    /// Get singleton registry (supports multiple factories per key for disambiguation)
    static auto GetRegistry() -> std::unordered_map<Key, std::vector<FactoryFunction>, KeyHash, KeyEqual>&;
};

}  // namespace openxml::core

#endif  // OPENXML_CORE_ELEMENTFACTORY_HPP
