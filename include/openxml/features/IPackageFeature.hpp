#ifndef OPENXML_FEATURES_IPACKAGEFEATURE_HPP
#define OPENXML_FEATURES_IPACKAGEFEATURE_HPP

#include "openxml/features/IFeature.hpp"

namespace openxml::packaging {
class OpenXmlPackage;
}

namespace openxml::features {

/// Package capability flags
///
/// Describes what operations are supported by the underlying package implementation.
enum class PackageCapabilities : unsigned {
    None = 0,
    Readable = 1 << 0,   ///< Package can be read
    Writable = 1 << 1,   ///< Package can be written/saved
    Reloadable = 1 << 2, ///< Package supports reload
};

/// Bitwise OR for PackageCapabilities
inline PackageCapabilities operator|(PackageCapabilities a, PackageCapabilities b) {
    return static_cast<PackageCapabilities>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}

/// Bitwise AND for PackageCapabilities
inline PackageCapabilities operator&(PackageCapabilities a, PackageCapabilities b) {
    return static_cast<PackageCapabilities>(static_cast<unsigned>(a) & static_cast<unsigned>(b));
}

/// Package-level feature interface
///
/// Provides access to the underlying OpenXML package and its capabilities.
/// Corresponds to IPackageFeature in C# SDK.
///
/// @see IFeature
/// @see IFeatureCollection
class IPackageFeature : public IFeature {
   public:
    ~IPackageFeature() override = default;

    /// Get the owning package
    [[nodiscard]] virtual packaging::OpenXmlPackage* GetPackage() const = 0;

    /// Get the capabilities of the package
    [[nodiscard]] virtual PackageCapabilities GetCapabilities() const = 0;

   protected:
    IPackageFeature() = default;
};

}  // namespace openxml::features

#endif  // OPENXML_FEATURES_IPACKAGEFEATURE_HPP
