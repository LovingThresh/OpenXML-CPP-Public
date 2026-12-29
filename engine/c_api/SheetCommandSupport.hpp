#pragma once

/**
 * @file SheetCommandSupport.hpp
 * @brief Worksheet limits and locator defaults shared across command families.
 */

#include "SheetCommands.hpp"

#if OPENXML_ENABLE_SHEET

namespace ox::abi::cmd {

inline constexpr uint32_t kMaxSheetRows = 1048576;
inline constexpr uint32_t kMaxSheetCols = 16384;

template<class Request>
Text sheet_name(const Request& r) noexcept {
    return r.present_bits[0] & 1 ? text(r.sheet_locator) : Text("sheet:0");
}

} // namespace ox::abi::cmd

#endif
