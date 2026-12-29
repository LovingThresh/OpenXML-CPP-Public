#pragma once

/**
 * @file DeckCommandSupport.hpp
 * @brief Shared presentation value-tree and bounds conversions.
 */

#include "DeckCommands.hpp"
#include "ox/DeckTypes.hpp"

#if OPENXML_ENABLE_DECK

namespace ox::abi::cmd {

inline bool vt_node_to_number(const openxml_value_node_t& n, double& out) noexcept {
    if (n.kind == OPENXML_VALUE_KIND_INTEGER) { out = static_cast<double>(n.integer_value); return true; }
    if (n.kind == OPENXML_VALUE_KIND_NUMBER) { out = n.number_value; return true; }
    return false;
}

inline void parse_deck_bounds(const openxml_bounds_t* b, ox::DeckSlideRect& out) noexcept {
    if (!b) return;
    const auto bits = b->present_bits[0];
    out.has_x = (bits & 1u) != 0;
    out.has_y = (bits & 2u) != 0;
    out.has_w = (bits & 4u) != 0;
    out.has_h = (bits & 8u) != 0;
    out.present = (bits & 0xFu) != 0;
    if (out.has_x) out.x_emu = b->left_emu;
    if (out.has_y) out.y_emu = b->top_emu;
    if (out.has_w) out.w_emu = b->width_emu;
    if (out.has_h) out.h_emu = b->height_emu;
}

} // namespace ox::abi::cmd

#endif
