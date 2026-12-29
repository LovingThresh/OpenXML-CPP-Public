#include "ox/Package.hpp"
#include "openxml/internal/SchemaRegistry.hpp"

namespace ox::opc {
auto initialize_schemas() noexcept -> bool { return openxml::core::EnsureSchemas(); }
}  // namespace ox::opc
