#ifndef OPENXML_METADATA_SCHEMAVERSIONINFO_HPP
#define OPENXML_METADATA_SCHEMAVERSIONINFO_HPP

#include <cstddef>
#include <string_view>

namespace openxml::metadata {

/// Build-time schema, code generator, and SDK version metadata.
struct SchemaVersionInfo {
    std::string_view SdkVersion{"0.4.2"};
    std::string_view CodegenVersion{"2.0.0"};
    std::string_view SchemaDataVersion{"ECMA-376 / Open-XML-SDK"};
    std::size_t SchemaTypeCount{4332};
    std::size_t NamespaceCount{137};

    /// Return the schema/SDK version info for the current build.
    [[nodiscard]] static constexpr auto Current() noexcept -> const SchemaVersionInfo& {
        static constexpr SchemaVersionInfo kCurrent{};
        return kCurrent;
    }

    friend constexpr auto operator==(const SchemaVersionInfo&, const SchemaVersionInfo&) noexcept -> bool = default;
};

}  // namespace openxml::metadata

namespace openxml::core {
using openxml::metadata::SchemaVersionInfo;
}  // namespace openxml::core

#endif  // OPENXML_METADATA_SCHEMAVERSIONINFO_HPP
