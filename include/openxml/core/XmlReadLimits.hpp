#pragma once

#include <cstddef>

namespace openxml::core {

/// Per-XML-input budgets. Zero disables the corresponding limit.
/// Node/attribute counts include unknown markup, text, comments and instructions.
/// The node scan runs after pugixml parsing, before constructing the SDK DOM;
/// maxInputBytes bounds input allocation, not total parser memory.
struct XmlReadLimits {
    std::size_t maxInputBytes{256ULL * 1024 * 1024};
    std::size_t maxDepth{128};
    std::size_t maxNodes{1000000};
    std::size_t maxAttributes{1000000};
};

}  // namespace openxml::core
