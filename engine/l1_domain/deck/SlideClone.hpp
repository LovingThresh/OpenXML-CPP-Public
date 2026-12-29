#pragma once

/**
 * @file SlideClone.hpp
 * @brief Shared rules for owned slide relationships and cloning slides.
 */

#include "DeckInternal.hpp"

#if OPENXML_ENABLE_DECK

namespace ox::deck_detail::slides {

inline bool is_owned_slide_rel(Text rel_type) noexcept {
    return ends_with_ascii(rel_type, kNotesSlideRelSuffix) ||
           ends_with_ascii(rel_type, kCommentsRelSuffix) ||
           ends_with_ascii(rel_type, kChartRelSuffix);
}

auto clone_slide_into(Environment& env, SlabArena& arena, const PackageRoot* src_parts,
                      const ContentTypes& src_ct, Text src_slide_uri, PackageRoot* dst_parts,
                      ContentTypes& dst_ct, const PresentationInfo& dst_info,
                      Text dst_layout_override_uri, StagedOp& staged, UriReservations& extra_taken,
                      Vec<RelEntry>& dst_pres_rels, Text& out_new_slide_uri, Text& out_new_pres_rid,
                      Cancel cancel) noexcept -> Expected<void>;

} // namespace ox::deck_detail::slides

#endif // OPENXML_ENABLE_DECK
