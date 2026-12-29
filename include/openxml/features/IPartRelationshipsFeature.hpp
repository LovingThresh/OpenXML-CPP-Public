#ifndef OPENXML_FEATURES_IPARTRELATIONSHIPSFEATURE_HPP
#define OPENXML_FEATURES_IPARTRELATIONSHIPSFEATURE_HPP

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "openxml/features/IFeature.hpp"

namespace openxml::features {

/// Part relationships management feature interface
///
/// Provides programmatic access to the relationships of a part or package.
/// This feature allows querying and managing relationships without
/// directly accessing the relationship manager.
///
/// @see IFeature
class IPartRelationshipsFeature : public IFeature {
   public:
    ~IPartRelationshipsFeature() override = default;

    /// Get a relationship by ID
    ///
    /// @param id Relationship ID (e.g., "rId1")
    /// @return Pair of (relationship type, target URI), or nullopt if not found
    [[nodiscard]] virtual auto GetRelationship(std::string_view id)
        -> std::optional<std::pair<std::string, std::string>> = 0;

    /// Get all relationships of a given type
    ///
    /// @param relationshipType The relationship type URI
    /// @return Vector of (relationship ID, target URI) pairs
    [[nodiscard]] virtual auto GetRelationshipsByType(std::string_view relationshipType)
        -> std::vector<std::pair<std::string, std::string>> = 0;

    /// Create a new relationship
    ///
    /// @param id Relationship ID
    /// @param type Relationship type URI
    /// @param target Target URI
    virtual void CreateRelationship(std::string_view id, std::string_view type,
                                     std::string_view target) = 0;

    /// Delete a relationship by ID
    ///
    /// @param id Relationship ID to delete
    /// @return true if the relationship was found and deleted
    virtual bool DeleteRelationship(std::string_view id) = 0;

    /// Check if any relationships exist
    [[nodiscard]] virtual bool HasRelationships() const = 0;

   protected:
    IPartRelationshipsFeature() = default;
};

}  // namespace openxml::features

#endif  // OPENXML_FEATURES_IPARTRELATIONSHIPSFEATURE_HPP
