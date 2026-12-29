#pragma once

#include "openxml/internal/Utf8Validation.hpp"

#include <expected>
#include <memory>
#include <string>
#include <string_view>
#include <pugixml.hpp>
#include "openxml/core/XmlReadLimits.hpp"

namespace openxml::internal {

inline constexpr std::string_view kXmlResourceError = "XML resource limit exceeded";

// Iterative traversal avoids recursive work on hostile nesting before the SDK
// DOM is constructed. All top-level nodes participate, not just the first root.
inline auto ParseBoundedXml(pugi::xml_document& doc, std::string_view xml, const core::XmlReadLimits& limits,
                            unsigned options = pugi::parse_default | pugi::parse_comments | pugi::parse_pi,
                            pugi::xml_parse_result* syntax = nullptr)
    -> std::expected<void, std::string_view> {
    if (limits.maxInputBytes && xml.size() > limits.maxInputBytes)
        return std::unexpected(kXmlResourceError);
    const auto parsed = doc.load_buffer(xml.data(), xml.size(), options);
    if (syntax)
        *syntax = parsed;
    if (!parsed)
        return std::unexpected(std::string_view(parsed.description()));
    // pugixml can accept invalid bytes in UTF-8 text. Honor its encoding
    // detection so legitimate UTF-16/32 documents remain readable.
    std::size_t offset = 0;
    if (parsed.encoding == pugi::encoding_utf8 && !ValidateUtf8(xml, offset))
        return std::unexpected(std::string_view("Invalid UTF-8 byte sequence"));
    std::size_t nodes = 0, attributes = 0, depth = 1, roots = 0;
    auto node = doc.first_child();
    while (node) {
        if (node.parent() == doc && node.type() == pugi::node_element)
            ++roots;
        if ((limits.maxDepth && depth > limits.maxDepth) || (limits.maxNodes && ++nodes > limits.maxNodes))
            return std::unexpected(kXmlResourceError);
        for (auto attribute : node.attributes()) {
            (void)attribute;
            if (limits.maxAttributes && ++attributes > limits.maxAttributes)
                return std::unexpected(kXmlResourceError);
        }
        if (auto child = node.first_child()) {
            node = child;
            ++depth;
            continue;
        }
        while (node && !node.next_sibling()) {
            node = node.parent();
            if (depth)
                --depth;
        }
        if (node)
            node = node.next_sibling();
    }
    if (roots != 1)
        return std::unexpected(std::string_view("XML must contain exactly one document element"));
    return {};
}

}  // namespace openxml::internal

namespace openxml::core {
class OpenXmlElement;

namespace detail {
// Fragments historically report pugixml syntax errors verbatim. Both paths
// apply the same limits and build the DOM from the same checked document.
enum class XmlInput { Document, WrappedFragment };
auto LoadXmlDom(std::string_view xml, std::string& error, const XmlReadLimits& limits, XmlInput input)
    -> std::unique_ptr<OpenXmlElement>;
}  // namespace detail
}  // namespace openxml::core
