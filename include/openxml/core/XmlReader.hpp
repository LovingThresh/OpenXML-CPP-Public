#ifndef OPENXML_CORE_XMLREADER_HPP
#define OPENXML_CORE_XMLREADER_HPP

#include <expected>
#include <memory>
#include <string>
#include <string_view>

#include "openxml/export.hpp"
#include "openxml/core/XmlReadLimits.hpp"

namespace openxml::core {

class OpenXmlElement;

/// XML deserialization error type
enum class XmlReaderError {
    ParseError,             ///< XML parsing error
    InvalidStructure,       ///< Invalid XML structure
    UnknownElement,         ///< Unknown element type (not registered in factory)
    AttributeError,         ///< Attribute processing error
    ResourceLimitExceeded,  ///< XML input, depth, node or attribute budget exceeded
};

/// XML reader - Deserializes XML strings into element trees
///
/// XmlReader uses pugixml to parse XML and dynamically creates corresponding
/// C++ element instances through ElementFactory.
///
/// @example
/// ```cpp
/// std::string xml = R"(
///     <w:document xmlns:w="...">
///         <w:body>
///             <w:p>
///                 <w:r>
///                     <w:t>Hello World</w:t>
///                 </w:r>
///             </w:p>
///         </w:body>
///     </w:document>
/// )";
///
/// auto result = XmlReader::LoadFromXml(xml);
/// if (result) {
///     auto document = std::move(*result);
///     // Use document...
/// } else {
///     // Handle error...
/// }
/// ```
class OPENXML_API XmlReader {
   public:
    /// Load element tree from XML string
    ///
    /// @param xml XML string
    /// @return Returns root element on success, error on failure
    [[nodiscard]] static auto LoadFromXml(std::string_view xml)
        -> std::expected<std::unique_ptr<OpenXmlElement>, XmlReaderError>;

    /// Load element tree from XML string (with detailed error message)
    ///
    /// @param xml XML string
    /// @param errorMessage Output parameter, error message
    /// @return Returns root element on success, nullptr on failure
    [[nodiscard]] static auto LoadFromXml(std::string_view xml, std::string& errorMessage)
        -> std::unique_ptr<OpenXmlElement>;

    [[nodiscard]] static auto LoadFromXml(std::string_view xml, const XmlReadLimits& limits)
        -> std::expected<std::unique_ptr<OpenXmlElement>, XmlReaderError>;
    [[nodiscard]] static auto LoadFromXml(std::string_view xml, std::string& errorMessage, const XmlReadLimits& limits)
        -> std::unique_ptr<OpenXmlElement>;

   private:
    // Helper methods (implemented in .cpp)
    class Impl;
};

}  // namespace openxml::core

#endif  // OPENXML_CORE_XMLREADER_HPP
