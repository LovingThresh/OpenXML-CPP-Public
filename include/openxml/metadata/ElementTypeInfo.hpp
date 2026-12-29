#ifndef OPENXML_METADATA_ELEMENTTYPEINFO_HPP
#define OPENXML_METADATA_ELEMENTTYPEINFO_HPP

#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "openxml/export.hpp"

#include "AttributeMetadata.hpp"
#include "ElementCategory.hpp"
#include "ElementMetadata.hpp"
#include "MetadataError.hpp"
#include "OfficeVersion.hpp"

namespace openxml::metadata {

/// Canonical XML qualified name for element and metadata lookup.
struct QualifiedName {
    std::string_view NamespaceUri;
    std::string_view LocalName;
    std::string_view CanonicalPrefix;

    constexpr QualifiedName() = default;
    constexpr QualifiedName(std::string_view namespaceUri, std::string_view localName,
                            std::string_view canonicalPrefix = {}) noexcept
        : NamespaceUri(namespaceUri), LocalName(localName), CanonicalPrefix(canonicalPrefix) {}

    [[nodiscard]] constexpr auto IsEmpty() const noexcept -> bool { return LocalName.empty(); }

    [[nodiscard]] auto GetQualifiedName() const -> std::string {
        if (CanonicalPrefix.empty()) {
            return std::string(LocalName);
        }
        return std::string(CanonicalPrefix) + ":" + std::string(LocalName);
    }

    friend constexpr auto operator==(const QualifiedName& lhs, const QualifiedName& rhs) noexcept -> bool {
        return lhs.NamespaceUri == rhs.NamespaceUri && lhs.LocalName == rhs.LocalName;
    }
};

/// Content-model particle classification for child constraints.
enum class ParticleKind : std::uint8_t {
    Element = 0,
    Sequence = 1,
    Choice = 2,
    All = 3,
    Any = 4,
};

/// Child element content-model constraint entry.
struct ChildConstraint {
    QualifiedName ElementName;
    std::string_view SchemaTypeName;
    int MinOccurs{0};
    int MaxOccurs{-1};  ///< -1 means unbounded
    ParticleKind Kind{ParticleKind::Element};
    FileFormatVersions AvailableIn{FileFormatVersions::All};

    friend constexpr auto operator==(const ChildConstraint&, const ChildConstraint&) noexcept -> bool = default;
};

class ElementTypeInfo;

namespace detail {
[[nodiscard]] OPENXML_API auto BuildEnrichedElementTypeInfo(const ElementMetadata& metadata) -> ElementTypeInfo;
}  // namespace detail

/// High-level reflection wrapper around ElementMetadata and schema validation tables.
class ElementTypeInfo {
   public:
    using QualifiedNameType = openxml::metadata::QualifiedName;

    ElementTypeInfo() = default;

    /// Construct from an existing ElementMetadata descriptor (populated inline;
    /// use `ForMetadata` / `Of<T>()` for enriched schema particle constraints).
    explicit ElementTypeInfo(const ElementMetadata& metadata)
        : qualifiedName_(metadata.typeName.elementName_.namespaceUri_, metadata.typeName.elementName_.localName_,
                         metadata.typeName.elementName_.prefix_),
          availableIn_(AndLater(metadata.minVersion)),
          minVersion_(metadata.minVersion),
          schemaTypeName_(metadata.typeName.typeName_),
          cppClassName_(metadata.cppClassName),
          description_(metadata.description),
          category_(metadata.category),
          strictChildOrder_(metadata.strictChildOrder),
          metadata_(&metadata) {
        attributes_.reserve(metadata.validAttributes.size());
        for (const auto& attr : metadata.validAttributes) {
            attributes_.emplace_back(attr);
        }
        childConstraints_.reserve(metadata.validChildren.size());
        const ParticleKind defaultKind = metadata.strictChildOrder ? ParticleKind::Sequence : ParticleKind::Element;
        for (const auto& child : metadata.validChildren) {
            childConstraints_.push_back(ChildConstraint{
                .ElementName = QualifiedNameType(child.elementName_.namespaceUri_, child.elementName_.localName_,
                                                 child.elementName_.prefix_),
                .SchemaTypeName = child.typeName_,
                .MinOccurs = 0,
                .MaxOccurs = -1,
                .Kind = defaultKind,
                .AvailableIn = availableIn_,
            });
        }
    }

    /// Compile-time type reflection entry point (`ElementTypeInfo::Of<Paragraph>()`).
    template <typename T>
    [[nodiscard]] static auto Of() -> const ElementTypeInfo& {
        if constexpr (std::is_default_constructible_v<T> && !std::is_abstract_v<T>) {
            static const ElementTypeInfo cached = []() {
                const T instance{};
                return detail::BuildEnrichedElementTypeInfo(instance.GetMetadata());
            }();
            return cached;
        } else {
            return ForMetadata(EmptyMetadata);
        }
    }

    /// Runtime lookup/cache from an ElementMetadata instance (backing `OpenXmlElement::GetTypeInfo()`).
    [[nodiscard]] OPENXML_API static auto ForMetadata(const ElementMetadata& metadata) -> const ElementTypeInfo&;

    /// Canonical qualified name (`NamespaceUri`, `LocalName`, `CanonicalPrefix`).
    [[nodiscard]] auto QualifiedName() const noexcept -> const QualifiedNameType& { return qualifiedName_; }

    /// Child content-model constraints (particles, occurrences, version availability).
    [[nodiscard]] auto ChildConstraints() const noexcept -> std::span<const ChildConstraint> {
        return childConstraints_;
    }

    /// Declared schema attributes in schema order.
    [[nodiscard]] auto Attributes() const noexcept -> std::span<const AttributeInfo> { return attributes_; }

    /// Office file format versions in which this element is available.
    [[nodiscard]] auto AvailableIn() const noexcept -> FileFormatVersions { return availableIn_; }

    [[nodiscard]] auto MinVersion() const noexcept -> OfficeVersion { return minVersion_; }

    [[nodiscard]] auto SchemaTypeName() const noexcept -> std::string_view { return schemaTypeName_; }

    [[nodiscard]] auto CppClassName() const noexcept -> std::string_view { return cppClassName_; }

    [[nodiscard]] auto Description() const noexcept -> std::string_view { return description_; }

    [[nodiscard]] auto Category() const noexcept -> ElementCategory { return category_; }

    [[nodiscard]] auto StrictChildOrder() const noexcept -> bool { return strictChildOrder_; }

    [[nodiscard]] auto RawMetadata() const noexcept -> const ElementMetadata& {
        return metadata_ ? *metadata_ : EmptyMetadata;
    }

    [[nodiscard]] auto IsChildAllowed(std::string_view namespaceUri, std::string_view localName,
                                      OfficeVersion version = OfficeVersion::Microsoft365) const noexcept -> bool {
        const auto targetFlag = ToFileFormatVersion(version);
        for (const auto& child : childConstraints_) {
            if (child.ElementName.LocalName == localName &&
                (namespaceUri.empty() || child.ElementName.NamespaceUri.empty() ||
                 child.ElementName.NamespaceUri == namespaceUri)) {
                return HasFlag(child.AvailableIn, targetFlag);
            }
        }
        return false;
    }

    [[nodiscard]] auto FindAttribute(std::string_view namespaceUri, std::string_view localName) const
        -> std::expected<const AttributeInfo*, MetadataError> {
        for (const auto& attr : attributes_) {
            if (attr.QualifiedName.localName_ == localName &&
                (namespaceUri.empty() || attr.QualifiedName.namespaceUri_.empty() ||
                 attr.QualifiedName.namespaceUri_ == namespaceUri)) {
                return &attr;
            }
        }
        return std::unexpected(MetadataError{
            .code = MetadataErrorCode::UnknownAttribute,
            .message = "Unknown attribute: '" + std::string(localName) + "'",
            .input = std::string(localName),
        });
    }

   private:
    friend class ElementRegistry;
    friend OPENXML_API auto detail::BuildEnrichedElementTypeInfo(const ElementMetadata& metadata) -> ElementTypeInfo;

    QualifiedNameType qualifiedName_{};
    FileFormatVersions availableIn_{FileFormatVersions::All};
    OfficeVersion minVersion_{OfficeVersion::Office2007};
    std::string_view schemaTypeName_;
    std::string_view cppClassName_;
    std::string_view description_;
    ElementCategory category_{ElementCategory::Unknown};
    bool strictChildOrder_{false};
    std::vector<ChildConstraint> childConstraints_;
    std::vector<AttributeInfo> attributes_;
    const ElementMetadata* metadata_{&EmptyMetadata};
};

}  // namespace openxml::metadata

namespace openxml::core {
using openxml::metadata::ChildConstraint;
using openxml::metadata::ElementTypeInfo;
using openxml::metadata::ParticleKind;
using openxml::metadata::QualifiedName;
}  // namespace openxml::core

#endif  // OPENXML_METADATA_ELEMENTTYPEINFO_HPP
