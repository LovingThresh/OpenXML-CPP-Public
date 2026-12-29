#pragma once

/**
 * @file SheetDrawingInternal.hpp
 * @brief Part relationships and drawing anchors shared by charts, images and comments.
 */

#include "Worksheet.hpp"
#include "../tx/PackageRoot.hpp"
#include "../XmlWriter.hpp"

namespace ox::sheet::media {

using Kind = opc::Event::Kind;

inline constexpr Text kRelNs = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";

inline constexpr Text kDrawingRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/drawing";

inline constexpr Text kADrawNs = "http://schemas.openxmlformats.org/drawingml/2006/main";

bool eq_ascii(Text a, Text b) noexcept;
void write_xml_escaped(Writer& w, Text s) noexcept;
Text rels_uri_for_part(Environment& env, SlabArena& strings, Text part_uri) noexcept;
Text resolve_relative_uri(Environment& env, SlabArena& strings, Text base_part_uri, Text target) noexcept;
Text find_rel_target_by_type(const Document& doc, SlabArena& strings, Text base_part_uri,
                             Text rel_type, Cancel cancel) noexcept;
uint32_t next_numbered_part_index(const Document& doc, Text prefix, Text suffix) noexcept;
auto upsert_part_bytes(Document& doc, PackageRoot* parts, Text uri, Text content_type,
                       Text body, Cancel cancel) noexcept -> Expected<void>;
auto ensure_content_type_override(Document& doc, PackageRoot* parts, Text part_name_with_slash,
                                  Text content_type, Cancel cancel) noexcept -> Expected<void>;
auto append_relationship(Document& doc, PackageRoot* parts, SlabArena& strings, Text base_part_uri,
                         Text rel_type, Text target, Text& out_rid, Cancel cancel) noexcept -> Expected<void>;
auto ensure_worksheet_drawing_part(Document& doc, HybridTxEngine* writer, PackageRoot* parts,
                                   const Worksheet& ws, SlabArena& strings,
                                   Text& out_drawing_uri, Cancel cancel) noexcept -> Expected<void>;
auto append_anchor_to_drawing(Document& doc, PackageRoot* parts, Text drawing_uri,
                              Text anchor_xml, Cancel cancel) noexcept -> Expected<void>;
uint32_t next_drawing_nv_id(Text dxml) noexcept;

} // namespace ox::sheet::media
