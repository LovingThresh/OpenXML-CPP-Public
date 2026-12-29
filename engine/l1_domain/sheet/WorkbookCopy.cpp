/**
 * @file WorkbookCopy.cpp
 * @brief Copy worksheets, remapping styles, shared strings and related parts.
 */

#include "WorkbookInternal.hpp"

namespace ox::sheet::workbook {

auto remap_worksheet_styles(Environment& env, Text ws_xml, const Vec<uint32_t>& xf_map,
                            Cancel cancel, String& out_xml) noexcept -> Expected<void> {
    out_xml.clear();
    bool any_diff = false;
    for (std::size_t i = 0; i < xf_map.size(); ++i) {
        if (xf_map[i] != i) { any_diff = true; break; }
    }
    if (!any_diff && xf_map.size() > 0 && !ws_xml.contains(" s=\"") && !ws_xml.contains(" style=\"")) {
        if (!out_xml.append(ws_xml.data(), ws_xml.size())) return budget;
        return {};
    }

    struct Patch { std::size_t start, end; Text replacement; };
    SlabArena arena(env.memory, Budget::staging);
    Vec<Patch> patches(env.memory, Budget::staging);

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, ws_xml, {.cancel = cancel}); !r) return r;
    String upd_tag(env.memory, Budget::staging);
    auto remap_id = [&](unsigned src_id) noexcept -> uint32_t {
        return src_id < xf_map.size() ? xf_map[src_id] : 0u;
    };
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind != Kind::Start || !spreadsheet_ns(*e)) continue;
        Text attr_name;
        if ((e->local() == "c" || e->local() == "row") && !e->attr("s").empty()) attr_name = "s";
        else if (e->local() == "col" && !e->attr("style").empty()) attr_name = "style";
        else continue;
        unsigned sid = 0;
        if (!number(e->attr(attr_name), sid)) continue;
        const uint32_t mapped = remap_id(sid);
        if (mapped == sid) continue;
        char nbuf[16];
        auto [p, ec] = std::to_chars(nbuf, nbuf + sizeof(nbuf), mapped);
        if (ec != std::errc{}) return invalid;
        if (auto r = set_or_replace_attr(env, e->bytes, attr_name,
                                         Text(nbuf, static_cast<std::size_t>(p - nbuf)), false, upd_tag); !r) return r;
        auto saved = keep(arena, Text(upd_tag.data(), upd_tag.size()));
        if (!saved) return std::unexpected(saved.error());
        const std::size_t s = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
        if (!patches.push({s, s + e->bytes.size(), *saved})) return budget;
    }

    if (patches.size() == 0) {
        if (!out_xml.append(ws_xml.data(), ws_xml.size())) return budget;
        return {};
    }
    Writer out(env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < patches.size(); ++i) {
        out << ws_xml.substr(cursor, patches[i].start - cursor) << patches[i].replacement;
        cursor = patches[i].end;
    }
    out << ws_xml.substr(cursor);
    if (!out.good()) return budget;
    if (!out_xml.append(out.text().data(), out.text().size())) return budget;
    return {};
}

auto resolve_relative_part_uri(Environment& env, Text owner_uri, Text target, String& out_uri) noexcept -> Expected<void> {
    out_uri.clear();
    if (target.empty()) return malformed;
    if (target.starts_with('/')) {
        target.remove_prefix(1);
        if (!out_uri.append(target.data(), target.size())) return budget;
        return {};
    }
    Text dir = owner_uri;
    const auto slash = dir.rfind('/');
    dir = (slash == Text::npos) ? Text{} : dir.substr(0, slash);
    while (target.starts_with("../") || target.starts_with("./")) {
        if (target.starts_with("./")) {
            target.remove_prefix(2);
        } else {
            target.remove_prefix(3);
            if (!dir.empty()) {
                const auto pslash = dir.rfind('/');
                dir = (pslash == Text::npos) ? Text{} : dir.substr(0, pslash);
            }
        }
    }
    if (!dir.empty()) {
        if (!out_uri.append(dir.data(), dir.size()) || !out_uri.push('/')) return budget;
    }
    if (!out_uri.append(target.data(), target.size())) return budget;
    return {};
}

auto part_rels_uri(Environment& env, Text part_uri, String& out_uri) noexcept -> Expected<void> {
    out_uri.clear();
    const auto slash = part_uri.rfind('/');
    const Text dir = (slash == Text::npos) ? Text{} : part_uri.substr(0, slash + 1);
    const Text file = (slash == Text::npos) ? part_uri : part_uri.substr(slash + 1);
    if (!out_uri.append(dir.data(), dir.size()) ||
        !out_uri.append("_rels/", 6) ||
        !out_uri.append(file.data(), file.size()) ||
        !out_uri.append(".rels", 5)) return budget;
    return {};
}

Text mime_for_media_ext(Text ext_lower) noexcept {
    if (ext_lower == "png") return "image/png";
    if (ext_lower == "jpg" || ext_lower == "jpeg") return "image/jpeg";
    if (ext_lower == "gif") return "image/gif";
    if (ext_lower == "bmp") return "image/bmp";
    if (ext_lower == "svg") return "image/svg+xml";
    if (ext_lower == "webp") return "image/webp";
    if (ext_lower == "tif" || ext_lower == "tiff") return "image/tiff";
    return "application/octet-stream";
}

auto inline_shared_strings_for_copy(const Document& src_doc, Text src_locator,
                                    String& out_xml, Cancel cancel) noexcept -> Expected<void> {
    Worksheet ws(src_doc);
    if (auto r = ws.open(src_locator); !r) return r;
    const CellRange full{0, 0, max_rows, max_cols};
    if (auto r = ws.scan(full); !r) return r;

    // If no shared strings in source workbook, copy worksheet XML directly.
    if (ws.sst_uri.empty() || ws.rows.size() == 0) {
        if (!out_xml.append(ws.xml.data(), ws.xml.size())) return budget;
        return {};
    }

    // Materialize shared strings by reading bounding box values and replacing t="s" cells with inlineStr.
    unsigned min_r = max_rows, max_r = 0, min_c = max_cols, max_c = 0;
    for (std::size_t i = 0; i < ws.rows.size(); ++i) {
        const auto& row = ws.rows[i];
        if (row.count == 0) continue;
        min_r = (std::min)(min_r, row.index);
        max_r = (std::max)(max_r, row.index);
        min_c = (std::min)(min_c, ws.slots[row.first].col);
        max_c = (std::max)(max_c, ws.slots[row.first + row.count - 1].col);
    }
    if (min_r > max_r || min_c > max_c) {
        if (!out_xml.append(ws.xml.data(), ws.xml.size())) return budget;
        return {};
    }
    const CellRange bbox{min_r, min_c, max_r - min_r + 1, max_c - min_c + 1};
    Writer ref_w(src_doc.env);
    auto write_col = [&](unsigned c) noexcept {
        char buf[4];
        unsigned len = 0;
        for (unsigned n = c + 1; n; n = (n - 1) / 26) buf[len++] = static_cast<char>('A' + (n - 1) % 26);
        while (len) ref_w << Text(&buf[--len], 1);
    };
    write_col(bbox.col);
    ref_w << (bbox.row + 1) << ":";
    write_col(bbox.col + bbox.cols - 1);
    ref_w << (bbox.row + bbox.rows);
    if (!ref_w.good()) return budget;

    RangeData data(src_doc.env);
    if (auto r = src_doc.read_range(src_locator, ref_w.text(), data, false); !r) return r;

    Writer out(src_doc.env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < ws.rows.size(); ++i) {
        if (cancel.requested()) return cancelled;
        const auto& row = ws.rows[i];
        for (std::size_t j = 0; j < row.count; ++j) {
            const auto& slot = ws.slots[row.first + j];
            if (slot.xml.find("t=\"s\"") == Text::npos && slot.xml.find("t='s'") == Text::npos) continue;
            const std::size_t idx = size_t(row.index - bbox.row) * bbox.cols + (slot.col - bbox.col);
            if (idx >= data.cells.size() || data.cells[idx].kind != 2) continue;
            const std::size_t off = ws.offset(slot.xml);
            out << ws.xml.substr(cursor, off - cursor);
            cursor = off + slot.xml.size();
            out << "<" << ws.prefix << "c r=\"";
            char cbuf[4];
            unsigned clen = 0;
            for (unsigned n = slot.col + 1; n; n = (n - 1) / 26) cbuf[clen++] = static_cast<char>('A' + (n - 1) % 26);
            while (clen) out << Text(&cbuf[--clen], 1);
            out << (row.index + 1) << "\"";
            if (slot.style) out << " s=\"" << slot.style << "\"";
            out << " t=\"inlineStr\"><" << ws.prefix << "is><" << ws.prefix << "t";
            const Text txt = data.cells[idx].text;
            if (!txt.empty() && (txt.front() == ' ' || txt.back() == ' ' || txt.find('\n') != Text::npos)) {
                out << " xml:space=\"preserve\"";
            }
            out << ">";
            write_xml_escaped(out, txt);
            out << "</" << ws.prefix << "t></" << ws.prefix << "is></" << ws.prefix << "c>";
        }
    }
    out << ws.xml.substr(cursor);
    if (!out.good()) return budget;
    if (!out_xml.append(out.text().data(), out.text().size())) return budget;
    return {};
}

} // namespace ox::sheet::workbook

namespace ox {

auto Document::copy_sheet(HybridTxEngine* writer, Text source_locator, Bytes source_data,
                          Text source_path, Text new_name,
                          bool has_insert_index, uint32_t insert_index,
                          Blob* captured_source_data) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::workbook;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (!valid_sheet_name(new_name)) return invalid;

    WorkbookModel wb(env);
    if (auto r = wb.load(*this, cancel); !r) return std::unexpected(r.error());
    if (wb.name_exists(new_name)) return std::unexpected(InternalError::Conflict);

    const std::size_t dest_idx = has_insert_index ? insert_index : wb.entries.size();
    if (dest_idx > wb.entries.size()) return invalid;

    const Text src_loc = source_locator.empty() ? Text("sheet:0") : source_locator;
    String copied_xml(env.memory, Budget::staging);
    String copied_rels(env.memory, Budget::staging);
    bool has_rels = false;

    struct StagedPart { Text uri; Text mime; Blob body; Text ct_override; Text default_ext; };
    SlabArena stage_arena(env.memory, Budget::staging);
    Vec<StagedPart> staged_parts(env.memory, Budget::staging);
    String merged_styles_xml(env.memory, Budget::staging);
    String dst_styles_uri(env.memory, Budget::staging);
    bool styles_changed = false;

    auto uri_exists = [&](Text cand) noexcept -> bool {
        if (parts_->find(cand)) return true;
        for (std::size_t i = 0; i < staged_parts.size(); ++i) {
            if (staged_parts[i].uri == cand) return true;
        }
        return false;
    };

    if (source_data.empty() && source_path.empty()) {
        const std::size_t src_idx = wb.find_index(src_loc);
        if (src_idx == Text::npos) return stale;
        String src_uri(env.memory, Budget::staging);
        auto found = resolve_rel_target_uri(*this, wb.entries[src_idx].rid, src_uri, cancel);
        if (!found || !*found) return stale;
        const Text uri_t(src_uri.data(), src_uri.size());
        auto ws_blob = part(uri_t, cancel);
        if (!ws_blob) return std::unexpected(ws_blob.error());
        if (!copied_xml.append(ws_blob->text().data(), ws_blob->text().size())) return budget;

        const std::size_t slash = uri_t.rfind('/');
        if (slash != Text::npos) {
            Writer rel_uri(env);
            rel_uri << uri_t.substr(0, slash + 1) << "_rels/" << uri_t.substr(slash + 1) << ".rels";
            if (rel_uri.good()) {
                if (auto rblob = part(rel_uri.text(), cancel)) {
                    if (!copied_rels.append(rblob->text().data(), rblob->text().size())) return budget;
                    has_rels = true;
                }
            }
        }
    } else {
        Document external(env);
        if (!source_data.empty()) {
            if (auto r = external.open_package(source_data, false, false, cancel); !r) {
                return std::unexpected(r.error());
            }
        } else {
            // Read source ZIP file from disk.
            String path_z(env.memory, Budget::staging);
            if (!path_z.append(source_path.data(), source_path.size()) || !path_z.append("\0", 1)) return budget;
            std::FILE* fp = std::fopen(path_z.data(), "rb");
            if (!fp) return stale;
            String file_buf(env.memory, Budget::staging);
            char chunk[4096];
            for (;;) {
                const std::size_t got = std::fread(chunk, 1, sizeof(chunk), fp);
                if (got > 0) {
                    if (file_buf.size() + got > (64u << 20)) { std::fclose(fp); return invalid; }
                    if (!file_buf.append(chunk, got)) { std::fclose(fp); return budget; }
                }
                if (got < sizeof(chunk)) break;
            }
            std::fclose(fp);
            if (file_buf.size() == 0) return invalid;
            const Bytes bytes(reinterpret_cast<const std::byte*>(file_buf.data()), file_buf.size());
            if (captured_source_data) {
                auto pinned = env.blobs.copy(Text(file_buf.data(), file_buf.size()), Budget::undo);
                if (!pinned) return std::unexpected(pinned.error());
                *captured_source_data = std::move(*pinned);
            }
            if (auto r = external.open_package(bytes, false, false, cancel); !r) {
                return std::unexpected(r.error());
            }
        }

        Worksheet src_ws(external);
        if (auto r = src_ws.open(src_loc); !r) return std::unexpected(r.error());

        // 1. Inline shared strings.
        String raw_ws_xml(env.memory, Budget::staging);
        if (auto r = inline_shared_strings_for_copy(external, src_loc, raw_ws_xml, cancel); !r) {
            return std::unexpected(r.error());
        }

        // 2. Merge styles.xml and remap style indices in copied worksheet XML.
        Worksheet dst_ws_probe(*this);
        if (wb.entries.size() > 0) {
            (void)dst_ws_probe.open("sheet:0");
            if (!dst_ws_probe.styles_uri.empty()) {
                if (!dst_styles_uri.append(dst_ws_probe.styles_uri.data(), dst_ws_probe.styles_uri.size()))
                    return budget;
            }
        }
        Blob dst_sblob, src_sblob;
        Text dst_sxml, src_sxml;
        if (dst_styles_uri.size() > 0) {
            if (auto b = part(Text(dst_styles_uri.data(), dst_styles_uri.size()), cancel)) {
                dst_sblob = std::move(*b);
                dst_sxml = dst_sblob.text();
            }
        }
        if (!src_ws.styles_uri.empty()) {
            if (auto b = external.part(src_ws.styles_uri, cancel)) {
                src_sblob = std::move(*b);
                src_sxml = src_sblob.text();
            }
        }
        if (!src_sxml.empty()) {
            Vec<uint32_t> xf_map(env.memory, Budget::staging);
            if (auto r = build_merged_styles_xml(env, dst_sxml, src_sxml, xf_map, styles_changed,
                                                 merged_styles_xml, cancel); !r) {
                return std::unexpected(r.error());
            }
            if (auto r = remap_worksheet_styles(env, Text(raw_ws_xml.data(), raw_ws_xml.size()),
                                                xf_map, cancel, copied_xml); !r) {
                return std::unexpected(r.error());
            }
        } else {
            if (!copied_xml.append(raw_ws_xml.data(), raw_ws_xml.size())) return budget;
        }

        // 3. Migrate worksheet relationships (external links + drawing/image parts; reject unsupported internal deps).
        String src_rels_uri(env.memory, Budget::staging);
        if (auto r = part_rels_uri(env, src_ws.uri, src_rels_uri); !r) return std::unexpected(r.error());
        if (auto src_rblob = external.part(Text(src_rels_uri.data(), src_rels_uri.size()), cancel)) {
            opc::XmlPull rpull;
            if (auto r = rpull.open(env.memory, src_rblob->text(), {.cancel = cancel}); !r)
                return std::unexpected(r.error());
            Writer out_rels(env);
            out_rels << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                     << R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)";
            bool any_rel = false;
            for (;;) {
                auto e = rpull.next();
                if (!e) return std::unexpected(e.error());
                if (e->kind == Kind::Finished) break;
                if (e->kind != Kind::Start || e->depth != 2 || e->local() != "Relationship" ||
                    e->ns() != kRelsNs) continue;
                const Text rid = e->attr("Id");
                const Text rtype = e->attr("Type");
                const Text rtarget = e->attr("Target");
                const Text rmode = e->attr("TargetMode");
                if (rid.empty() || rtype.empty() || rtarget.empty()) return malformed;

                if (eq_ascii(rmode, "External")) {
                    out_rels << R"(<Relationship Id=")";
                    out_rels.escape_attr(rid);
                    out_rels << R"(" Type=")";
                    out_rels.escape_attr(rtype);
                    out_rels << R"(" Target=")";
                    out_rels.escape_attr(rtarget);
                    out_rels << R"(" TargetMode="External"/>)";
                    any_rel = true;
                } else if (rtype.ends_with("/drawing")) {
                    String src_draw_uri(env.memory, Budget::staging);
                    if (auto r = resolve_relative_part_uri(env, src_ws.uri, rtarget, src_draw_uri); !r)
                        return std::unexpected(r.error());
                    auto draw_blob = external.part(Text(src_draw_uri.data(), src_draw_uri.size()), cancel);
                    if (!draw_blob) return std::unexpected(draw_blob.error());

                    char draw_uri_buf[64], draw_rel_target[64];
                    Text dst_draw_uri, dst_draw_target;
                    for (unsigned idx = 1; idx < 100000u; ++idx) {
                        const int n = std::snprintf(draw_uri_buf, sizeof(draw_uri_buf), "xl/drawings/drawing%u.xml", idx);
                        if (n <= 0) break;
                        const Text cand(draw_uri_buf, static_cast<std::size_t>(n));
                        if (!uri_exists(cand)) {
                            const int tn = std::snprintf(draw_rel_target, sizeof(draw_rel_target), "../drawings/drawing%u.xml", idx);
                            auto ku = keep(stage_arena, cand);
                            if (!ku) return std::unexpected(ku.error());
                            dst_draw_uri = *ku;
                            dst_draw_target = tn > 0 ? Text(draw_rel_target, static_cast<std::size_t>(tn)) : Text{};
                            break;
                        }
                    }
                    if (dst_draw_uri.empty()) return budget;

                    // Stage drawing .rels (external + internal image parts).
                    String src_drels_uri(env.memory, Budget::staging);
                    if (auto r = part_rels_uri(env, Text(src_draw_uri.data(), src_draw_uri.size()), src_drels_uri); !r)
                        return std::unexpected(r.error());
                    if (auto src_dr_blob = external.part(Text(src_drels_uri.data(), src_drels_uri.size()), cancel)) {
                        opc::XmlPull dpull;
                        if (auto r = dpull.open(env.memory, src_dr_blob->text(), {.cancel = cancel}); !r)
                            return std::unexpected(r.error());
                        Writer drels(env);
                        drels << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                              << R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)";
                        bool any_drel = false;
                        for (;;) {
                            auto de = dpull.next();
                            if (!de) return std::unexpected(de.error());
                            if (de->kind == Kind::Finished) break;
                            if (de->kind != Kind::Start || de->depth != 2 || de->local() != "Relationship" ||
                                de->ns() != kRelsNs) continue;
                            const Text drid = de->attr("Id");
                            const Text drtype = de->attr("Type");
                            const Text drtarget = de->attr("Target");
                            const Text drmode = de->attr("TargetMode");
                            if (eq_ascii(drmode, "External")) {
                                drels << R"(<Relationship Id=")";
                                drels.escape_attr(drid);
                                drels << R"(" Type=")";
                                drels.escape_attr(drtype);
                                drels << R"(" Target=")";
                                drels.escape_attr(drtarget);
                                drels << R"(" TargetMode="External"/>)";
                                any_drel = true;
                            } else if (drtype.ends_with("/image")) {
                                String src_img_uri(env.memory, Budget::staging);
                                if (auto r = resolve_relative_part_uri(env, Text(src_draw_uri.data(), src_draw_uri.size()),
                                                                       drtarget, src_img_uri); !r)
                                    return std::unexpected(r.error());
                                auto img_blob = external.part(Text(src_img_uri.data(), src_img_uri.size()), cancel);
                                if (!img_blob) return std::unexpected(img_blob.error());

                                const Text img_src_t(src_img_uri.data(), src_img_uri.size());
                                const auto dot = img_src_t.rfind('.');
                                String ext_buf(env.memory, Budget::staging);
                                if (dot != Text::npos && dot + 1 < img_src_t.size()) {
                                    for (char c : img_src_t.substr(dot + 1)) {
                                        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
                                        if (!ext_buf.push(c)) return budget;
                                    }
                                } else {
                                    if (!ext_buf.append("bin", 3)) return budget;
                                }
                                auto kext = keep(stage_arena, Text(ext_buf.data(), ext_buf.size()));
                                if (!kext) return std::unexpected(kext.error());
                                const Text mime = mime_for_media_ext(*kext);

                                char img_uri_buf[96], img_rel_target[96];
                                Text dst_img_uri, dst_img_target;
                                for (unsigned m = 1; m < 100000u; ++m) {
                                    const int n = std::snprintf(img_uri_buf, sizeof(img_uri_buf),
                                                                "xl/media/image%u.%.*s", m,
                                                                static_cast<int>(kext->size()), kext->data());
                                    if (n <= 0) break;
                                    const Text cand(img_uri_buf, static_cast<std::size_t>(n));
                                    if (!uri_exists(cand)) {
                                        const int tn = std::snprintf(img_rel_target, sizeof(img_rel_target),
                                                                     "../media/image%u.%.*s", m,
                                                                     static_cast<int>(kext->size()), kext->data());
                                        auto ku = keep(stage_arena, cand);
                                        if (!ku) return std::unexpected(ku.error());
                                        dst_img_uri = *ku;
                                        dst_img_target = tn > 0 ? Text(img_rel_target, static_cast<std::size_t>(tn)) : Text{};
                                        break;
                                    }
                                }
                                if (dst_img_uri.empty()) return budget;
                                if (!staged_parts.push({dst_img_uri, mime, std::move(*img_blob), {}, *kext})) return budget;

                                drels << R"(<Relationship Id=")";
                                drels.escape_attr(drid);
                                drels << R"(" Type=")";
                                drels.escape_attr(drtype);
                                drels << R"(" Target=")";
                                drels.escape_attr(dst_img_target);
                                drels << R"("/>)";
                                any_drel = true;
                            } else {
                                return std::unexpected(InternalError::Conflict);
                            }
                        }
                        if (any_drel) {
                            drels << "</Relationships>";
                            if (!drels.good()) return budget;
                            String dst_drels_uri(env.memory, Budget::staging);
                            if (auto r = part_rels_uri(env, dst_draw_uri, dst_drels_uri); !r)
                                return std::unexpected(r.error());
                            auto kdru = keep(stage_arena, Text(dst_drels_uri.data(), dst_drels_uri.size()));
                            auto drbody = env.blobs.copy(drels.text(), Budget::private_chunks);
                            if (!kdru || !drbody) return budget;
                            if (!staged_parts.push({*kdru, "application/vnd.openxmlformats-package.relationships+xml",
                                                    std::move(*drbody), {}, {}})) return budget;
                        }
                    }

                    auto dbody = env.blobs.copy(draw_blob->text(), Budget::private_chunks);
                    if (!dbody) return std::unexpected(dbody.error());
                    constexpr Text kDrawCt = "application/vnd.openxmlformats-officedocument.drawing+xml";
                    if (!staged_parts.push({dst_draw_uri, kDrawCt, std::move(*dbody), kDrawCt, {}})) return budget;

                    out_rels << R"(<Relationship Id=")";
                    out_rels.escape_attr(rid);
                    out_rels << R"(" Type=")";
                    out_rels.escape_attr(rtype);
                    out_rels << R"(" Target=")";
                    out_rels.escape_attr(dst_draw_target);
                    out_rels << R"("/>)";
                    any_rel = true;
                } else {
                    // Reject unsupported internal worksheet relationships before mutating destination.
                    return std::unexpected(InternalError::Conflict);
                }
            }
            if (any_rel) {
                out_rels << "</Relationships>";
                if (!out_rels.good()) return budget;
                if (!copied_rels.append(out_rels.text().data(), out_rels.text().size())) return budget;
                has_rels = true;
            }
        }
    }

    auto rels = part("xl/_rels/workbook.xml.rels", cancel);
    if (!rels) return std::unexpected(rels.error());
    char rid_buf[32];
    const Text rid = allocate_next_rid(rels->text(), rid_buf, sizeof(rid_buf));
    char uri_buf[64], target_buf[64];
    Text ws_target;
    const Text ws_uri = allocate_next_sheet_uri(*parts_, uri_buf, sizeof(uri_buf), target_buf, sizeof(target_buf), ws_target);
    if (ws_uri.empty()) return budget;

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    if (styles_changed) {
        if (auto r = install_styles_xml(*this, parts_, writer,
                                        Text(dst_styles_uri.data(), dst_styles_uri.size()),
                                        Text(merged_styles_xml.data(), merged_styles_xml.size()), cancel); !r) {
            return std::unexpected(r.error());
        }
    }

    // Commit staged media/drawing parts and update [Content_Types].xml.
    for (std::size_t i = 0; i < staged_parts.size(); ++i) {
        auto& sp = staged_parts[i];
        auto mime_blob = env.blobs.copy(sp.mime, Budget::shared_baseline);
        if (!mime_blob) return std::unexpected(mime_blob.error());
        if (auto r = parts_->add(sp.uri, *mime_blob, opc::RawBytes{std::move(sp.body)}); !r)
            return std::unexpected(r.error());
        parts_->payload_bytes += parts_->items[parts_->items.size() - 1].retained_bytes();

        if (!sp.ct_override.empty() || !sp.default_ext.empty()) {
            if (auto ct_idx = parts_->find("[Content_Types].xml")) {
                auto ct_blob = parts_->items[*ct_idx].materialize(env.blobs, cancel);
                if (!ct_blob) return std::unexpected(ct_blob.error());
                Text cxml = ct_blob->text();
                auto close = cxml.rfind("</Types>");
                if (close == Text::npos) return malformed;
                Writer cw(env);
                if (!sp.ct_override.empty()) {
                    cw << cxml.substr(0, close)
                       << "<Override PartName=\"/" << sp.uri << "\" ContentType=\"" << sp.ct_override << "\"/>"
                       << cxml.substr(close);
                } else {
                    Writer pat(env);
                    pat << "Extension=\"" << sp.default_ext << "\"";
                    if (pat.good() && cxml.find(pat.text()) == Text::npos) {
                        cw << cxml.substr(0, close)
                           << "<Default Extension=\"" << sp.default_ext << "\" ContentType=\"" << sp.mime << "\"/>"
                           << cxml.substr(close);
                    }
                }
                if (cw.good() && cw.text().size() > 0) {
                    auto ccopy = env.blobs.copy(cw.text(), Budget::private_chunks);
                    if (!ccopy) return std::unexpected(ccopy.error());
                    const auto prev = parts_->items[*ct_idx].retained_bytes();
                    if (auto r = parts_->replace(*ct_idx, opc::RawBytes{std::move(*ccopy)}); !r)
                        return std::unexpected(r.error());
                    parts_->payload_bytes = parts_->payload_bytes - prev + parts_->items[*ct_idx].retained_bytes();
                }
            }
        }
    }

    if (auto r = add_part_with_rel_and_ct(*this, parts_, ws_uri, ws_target,
                                          Text(copied_xml.data(), copied_xml.size()), rid, cancel); !r) {
        return std::unexpected(r.error());
    }

    if (has_rels) {
        const std::size_t slash = ws_uri.rfind('/');
        if (slash != Text::npos) {
            Writer new_rel_uri(env);
            new_rel_uri << ws_uri.substr(0, slash + 1) << "_rels/" << ws_uri.substr(slash + 1) << ".rels";
            if (new_rel_uri.good()) {
                auto rmime = env.blobs.copy("application/vnd.openxmlformats-package.relationships+xml", Budget::shared_baseline);
                auto rbody = env.blobs.copy(Text(copied_rels.data(), copied_rels.size()), Budget::private_chunks);
                if (!rmime || !rbody) return budget;
                if (auto r = parts_->add(new_rel_uri.text(), *rmime, opc::RawBytes{std::move(*rbody)}); !r) {
                    return std::unexpected(r.error());
                }
                parts_->payload_bytes += parts_->items[parts_->items.size() - 1].retained_bytes();
            }
        }
    }

    const uint32_t highest_sid = wb.max_sheet_id > max_retired_sheet_id_ ? wb.max_sheet_id : max_retired_sheet_id_;
    const uint32_t new_sid = highest_sid + 1;
    max_retired_sheet_id_ = new_sid;
    Writer out(env);
    out << wb.xml.substr(0, wb.sheets_tag_start) << "<" << wb.prefix << "sheets>";
    for (std::size_t i = 0; i <= wb.entries.size(); ++i) {
        if (i == dest_idx) {
            out << "<" << wb.prefix << "sheet name=\"";
            write_xml_escaped(out, new_name);
            out << "\" sheetId=\"" << new_sid << "\" r:id=\"" << rid << "\"/>";
        }
        if (i < wb.entries.size()) out << wb.entries[i].raw;
    }
    out << "</" << wb.prefix << "sheets>" << wb.xml.substr(wb.sheets_tag_end);
    if (!out.good()) return budget;

    Text final_wb = out.text();
    String remapped_wb(env.memory, Budget::staging);
    if (auto r = remap_defined_names_local_sheet_id(
            env, final_wb,
            [dest_idx](int64_t old_id) noexcept { return old_id >= static_cast<int64_t>(dest_idx) ? old_id + 1 : old_id; },
            cancel, remapped_wb); !r) {
        return std::unexpected(r.error());
    }
    final_wb = Text(remapped_wb.data(), remapped_wb.size());

    String shifted_wb(env.memory, Budget::staging);
    uint32_t cur_active = 0;
    if (read_active_tab(env, final_wb, cur_active) && dest_idx <= cur_active) {
        if (auto r = update_active_tab_in_wb(env, final_wb, wb.prefix, cur_active + 1, false, shifted_wb); !r) {
            return std::unexpected(r.error());
        }
        final_wb = Text(shifted_wb.data(), shifted_wb.size());
    }

    if (auto r = write_xml(writer, "xl/workbook.xml", final_wb, cancel); !r) return std::unexpected(r.error());
    return 1u;
}

} // namespace ox
