#pragma once
#include <memory>
#include <span>
#include <string_view>

namespace openxml::core {
class OpenXmlElement;
struct SchemaEntry {
    std::string_view uri, local;
    std::unique_ptr<OpenXmlElement> (*maker)();
};
[[nodiscard]] auto InstallSchemas(std::span<const SchemaEntry>) -> bool;
[[nodiscard]] auto EnsureSchemas() -> bool;
[[nodiscard]] auto ResolveChild(std::string_view local, std::string_view uri, const OpenXmlElement* parent,
                                const void* node) -> std::unique_ptr<OpenXmlElement>;
}

namespace openxml::packaging {
void EnsureParts();
}
