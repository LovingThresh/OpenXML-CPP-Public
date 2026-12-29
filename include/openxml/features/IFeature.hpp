#ifndef OPENXML_FEATURES_IFEATURE_HPP
#define OPENXML_FEATURES_IFEATURE_HPP

namespace openxml::features {

/// Feature base interface
///
/// Base class for all Feature types. The Feature system is the core extension
/// mechanism of the OpenXML SDK, allowing functionality to be added at runtime
/// to elements, Parts, and Packages.
///
/// Feature system design philosophy:
/// - **Dependency Inversion**: Core classes do not depend on concrete implementations,
///   functionality is accessed through Feature interfaces
/// - **Extensibility**: New features can be added as new Features without modifying core classes
/// - **Inheritance Chain**: Features are inherited from Package → Part → Element,
///   children can access parent Features
///
/// Common Feature types:
/// - IElementMetadata: Schema metadata for elements
/// - IPackageFeature: Package-level functionality
/// - IPartFactoryFeature: Part factory
/// - IValidationFeature: Validation functionality
///
/// @see IFeatureCollection
/// @see FeatureCollection
class IFeature {
   public:
    virtual ~IFeature() = default;

   protected:
    IFeature() = default;
    IFeature(const IFeature&) = default;
    IFeature& operator=(const IFeature&) = default;
    IFeature(IFeature&&) = default;
    IFeature& operator=(IFeature&&) = default;
};

}  // namespace openxml::features

#endif  // OPENXML_FEATURES_IFEATURE_HPP
