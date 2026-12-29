/**
 * @file SheetDrawings.cpp
 * @brief Related parts, DrawingML anchors and spreadsheet image operations.
 */

#include "SheetDrawingInternal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ox::sheet::media {

constexpr Text kPkgRelNs = "http://schemas.openxmlformats.org/package/2006/relationships";
constexpr Text kRelsContentType = "application/vnd.openxmlformats-package.relationships+xml";

constexpr Text kDrawingContentType = "application/vnd.openxmlformats-officedocument.drawing+xml";

constexpr Text kImageRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/image";

constexpr Text kXdrNs = "http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing";

constexpr Text kSvgNs = "http://schemas.microsoft.com/office/drawing/2016/SVG/main";

bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return true;
}

void write_xml_escaped(Writer& w, Text s) noexcept {
    for (std::size_t i = 0; i < s.size(); ++i) {
        switch (s[i]) {
        case '&': w << "&amp;"; break;
        case '<': w << "&lt;"; break;
        case '>': w << "&gt;"; break;
        case '"': w << "&quot;"; break;
        case '\'': w << "&apos;"; break;
        default: w << s.substr(i, 1); break;
        }
    }
}

Text rels_uri_for_part(Environment& env, SlabArena& strings, Text part_uri) noexcept {
    const auto slash = part_uri.rfind('/');
    Writer w(env);
    if (slash == Text::npos) {
        w << "_rels/" << part_uri << ".rels";
    } else {
        w << part_uri.substr(0, slash + 1) << "_rels/" << part_uri.substr(slash + 1) << ".rels";
    }
    if (!w.good()) return {};
    auto k = keep(strings, w.text());
    return k ? *k : Text{};
}

Text resolve_relative_uri(Environment& env, SlabArena& strings, Text base_part_uri, Text target) noexcept {
    if (target.empty()) return {};
    if (target[0] == '/') {
        auto k = keep(strings, target.substr(1));
        return k ? *k : Text{};
    }
    const auto slash = base_part_uri.rfind('/');
    Text dir = (slash == Text::npos) ? Text{} : base_part_uri.substr(0, slash);
    Text t = target;
    while (t.starts_with("../")) {
        t = t.substr(3);
        const auto p = dir.rfind('/');
        dir = (p == Text::npos) ? Text{} : dir.substr(0, p);
    }
    Writer w(env);
    if (!dir.empty()) w << dir << "/";
    w << t;
    if (!w.good()) return {};
    auto k = keep(strings, w.text());
    return k ? *k : Text{};
}

Text allocate_next_rid(Text rels_xml, char* buf, std::size_t cap) noexcept {
    unsigned max_id = 0;
    std::size_t pos = 0;
    while ((pos = rels_xml.find("Id=\"rId", pos)) != Text::npos) {
        pos += 7;
        std::size_t end = pos;
        while (end < rels_xml.size() && rels_xml[end] >= '0' && rels_xml[end] <= '9') ++end;
        unsigned v = 0;
        if (end > pos && number(rels_xml.substr(pos, end - pos), v) && v > max_id) max_id = v;
        pos = end;
    }
    const int n = std::snprintf(buf, cap, "rId%u", max_id + 1);
    return n > 0 ? Text(buf, static_cast<std::size_t>(n)) : Text("rId1");
}

Text find_rel_target_by_type(const Document& doc, SlabArena& strings, Text base_part_uri,
                             Text rel_type, Cancel cancel) noexcept {
    const Text rels_uri = rels_uri_for_part(doc.env, strings, base_part_uri);
    if (rels_uri.empty()) return {};
    auto blob = doc.part(rels_uri, cancel);
    if (!blob) return {};
    opc::XmlPull p;
    if (!p.open(doc.env.memory, blob->text(), {.cancel = cancel})) return {};
    for (;;) {
        auto ev = p.next();
        if (!ev || ev->kind == Kind::Finished) break;
        if (ev->kind == Kind::Start && ev->local() == "Relationship") {
            if (ev->attr("Type") == rel_type) {
                return resolve_relative_uri(doc.env, strings, base_part_uri, ev->attr("Target"));
            }
        }
    }
    return {};
}

uint32_t next_numbered_part_index(const Document& doc, Text prefix, Text suffix) noexcept {
    uint32_t max_n = 0;
    const uint32_t count = doc.part_count();
    for (uint32_t i = 0; i < count; ++i) {
        const Text uri = doc.part_uri_at(i);
        if (!uri.starts_with(prefix) || !uri.ends_with(suffix)) continue;
        if (uri.size() <= prefix.size() + suffix.size()) continue;
        const Text num_str = uri.substr(prefix.size(), uri.size() - prefix.size() - suffix.size());
        unsigned v = 0;
        if (number(num_str, v) && v > max_n) max_n = v;
    }
    return max_n + 1u;
}

auto upsert_part_bytes(Document& doc, PackageRoot* parts, Text uri, Text content_type,
                       Text body, Cancel cancel) noexcept -> Expected<void> {
    auto copy = doc.env.blobs.copy(body, Budget::private_chunks);
    if (!copy) return std::unexpected(copy.error());
    if (auto idx = parts->find(uri)) {
        const auto prev = parts->items[*idx].retained_bytes();
        if (auto r = parts->replace(*idx, opc::RawBytes{std::move(*copy)}); !r) return r;
        parts->payload_bytes = parts->payload_bytes - prev + parts->items[*idx].retained_bytes();
        return {};
    }
    auto mime = doc.env.blobs.copy(content_type, Budget::shared_baseline);
    if (!mime) return std::unexpected(mime.error());
    if (auto r = parts->add(uri, *mime, opc::RawBytes{std::move(*copy)}); !r) return r;
    parts->payload_bytes += parts->items[parts->items.size() - 1].retained_bytes();
    (void)cancel;
    return {};
}

auto ensure_content_type_override(Document& doc, PackageRoot* parts, Text part_name_with_slash,
                                  Text content_type, Cancel cancel) noexcept -> Expected<void> {
    auto ct_idx = parts->find("[Content_Types].xml");
    if (!ct_idx) return {};
    auto ct_blob = parts->items[*ct_idx].materialize(doc.env.blobs, cancel);
    if (!ct_blob) return std::unexpected(ct_blob.error());
    Text cxml = ct_blob->text();
    if (cxml.find(part_name_with_slash) != Text::npos) return {};
    const auto close = cxml.rfind("</Types>");
    if (close == Text::npos) return malformed;
    Writer w(doc.env);
    w << cxml.substr(0, close)
      << "<Override PartName=\"" << part_name_with_slash << "\" ContentType=\"" << content_type << "\"/>"
      << cxml.substr(close);
    if (!w.good()) return budget;
    return upsert_part_bytes(doc, parts, "[Content_Types].xml", "application/xml", w.text(), cancel);
}

auto append_relationship(Document& doc, PackageRoot* parts, SlabArena& strings, Text base_part_uri,
                         Text rel_type, Text target, Text& out_rid, Cancel cancel) noexcept -> Expected<void> {
    const Text rels_uri = rels_uri_for_part(doc.env, strings, base_part_uri);
    if (rels_uri.empty()) return budget;
    char rid_buf[32];
    if (auto rel_idx = parts->find(rels_uri)) {
        auto rel_blob = parts->items[*rel_idx].materialize(doc.env.blobs, cancel);
        if (!rel_blob) return std::unexpected(rel_blob.error());
        Text rxml = rel_blob->text();
        // Reuse existing relationship if same type and target already exist.
        {
            opc::XmlPull p;
            if (p.open(doc.env.memory, rxml, {.cancel = cancel})) {
                for (;;) {
                    auto ev = p.next();
                    if (!ev || ev->kind == Kind::Finished) break;
                    if (ev->kind == Kind::Start && ev->local() == "Relationship") {
                        if (ev->attr("Type") == rel_type && ev->attr("Target") == target) {
                            auto k = keep(strings, ev->attr("Id"));
                            if (!k) return std::unexpected(k.error());
                            out_rid = *k;
                            return {};
                        }
                    }
                }
            }
        }
        const auto close = rxml.rfind("</Relationships>");
        if (close == Text::npos) return malformed;
        Text rid = allocate_next_rid(rxml, rid_buf, sizeof(rid_buf));
        auto rk = keep(strings, rid);
        if (!rk) return std::unexpected(rk.error());
        out_rid = *rk;
        Writer rw(doc.env);
        rw << rxml.substr(0, close)
           << "<Relationship Id=\"" << out_rid << "\" Type=\"" << rel_type << "\" Target=\"" << target << "\"/>"
           << rxml.substr(close);
        if (!rw.good()) return budget;
        return upsert_part_bytes(doc, parts, rels_uri, kRelsContentType, rw.text(), cancel);
    }
    out_rid = "rId1";
    Writer rw(doc.env);
    rw << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
       << "<Relationships xmlns=\"" << kPkgRelNs << "\">"
       << "<Relationship Id=\"rId1\" Type=\"" << rel_type << "\" Target=\"" << target << "\"/>"
       << "</Relationships>";
    if (!rw.good()) return budget;
    return upsert_part_bytes(doc, parts, rels_uri, kRelsContentType, rw.text(), cancel);
}

auto ensure_worksheet_drawing_part(Document& doc, HybridTxEngine* writer, PackageRoot* parts,
                                   const Worksheet& ws, SlabArena& strings,
                                   Text& out_drawing_uri, Cancel cancel) noexcept -> Expected<void> {
    Text existing = find_rel_target_by_type(doc, strings, ws.uri, kDrawingRelType, cancel);
    if (!existing.empty() && parts->find(existing)) {
        out_drawing_uri = existing;
        return {};
    }

    const uint32_t next_idx = next_numbered_part_index(doc, "xl/drawings/drawing", ".xml");
    char uri_buf[64], tgt_buf[64], ct_buf[64];
    const int un = std::snprintf(uri_buf, sizeof(uri_buf), "xl/drawings/drawing%u.xml", next_idx);
    const int tn = std::snprintf(tgt_buf, sizeof(tgt_buf), "../drawings/drawing%u.xml", next_idx);
    const int cn = std::snprintf(ct_buf, sizeof(ct_buf), "/xl/drawings/drawing%u.xml", next_idx);
    auto uk = keep(strings, Text(uri_buf, static_cast<std::size_t>(un)));
    if (!uk) return std::unexpected(uk.error());
    out_drawing_uri = *uk;

    Writer dw(doc.env);
    dw << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
       << "<xdr:wsDr xmlns:xdr=\"" << kXdrNs << "\" xmlns:a=\"" << kADrawNs << "\" xmlns:r=\"" << kRelNs << "\"/>";
    if (!dw.good()) return budget;
    if (auto r = upsert_part_bytes(doc, parts, out_drawing_uri, kDrawingContentType, dw.text(), cancel); !r) return r;
    if (auto r = ensure_content_type_override(doc, parts, Text(ct_buf, static_cast<std::size_t>(cn)),
                                              kDrawingContentType, cancel); !r) return r;

    Text rid;
    if (auto r = append_relationship(doc, parts, strings, ws.uri, kDrawingRelType,
                                     Text(tgt_buf, static_cast<std::size_t>(tn)), rid, cancel); !r) return r;

    // Insert <drawing r:id="..."/> into worksheet XML (ensuring xmlns:r on <worksheet>).
    const Text ws_xml = ws.xml;
    const auto ws_start = ws_xml.find("<worksheet");
    const auto ws_tag_end = (ws_start != Text::npos) ? ws_xml.find('>', ws_start) : Text::npos;
    const bool need_r_ns = (ws_tag_end != Text::npos) &&
                           (ws_xml.substr(ws_start, ws_tag_end - ws_start).find("xmlns:r=") == Text::npos);

    Writer out(doc.env);
    Text tail = ws_xml;
    if (need_r_ns) {
        out << ws_xml.substr(0, ws_tag_end) << " xmlns:r=\"" << kRelNs << "\"";
        tail = ws_xml.substr(ws_tag_end);
    }
    auto insert_at = tail.find("<legacyDrawing");
    if (insert_at == Text::npos) insert_at = tail.find("<tableParts");
    if (insert_at == Text::npos) insert_at = tail.find("<extLst");
    if (insert_at == Text::npos) insert_at = tail.rfind("</worksheet>");
    if (insert_at == Text::npos) return malformed;
    out << tail.substr(0, insert_at) << "<drawing r:id=\"" << rid << "\"/>" << tail.substr(insert_at);
    if (!out.good()) return budget;
    return doc.write_xml(writer, ws.uri, out.text(), cancel);
}

auto append_anchor_to_drawing(Document& doc, PackageRoot* parts, Text drawing_uri,
                              Text anchor_xml, Cancel cancel) noexcept -> Expected<void> {
    auto blob = doc.part(drawing_uri, cancel);
    if (!blob) return std::unexpected(blob.error());
    const Text dxml = blob->text();
    Writer out(doc.env);
    const auto close_tag = dxml.rfind("</xdr:wsDr>");
    if (close_tag != Text::npos) {
        out << dxml.substr(0, close_tag) << anchor_xml << dxml.substr(close_tag);
    } else {
        const auto self_close = dxml.rfind("/>");
        if (self_close == Text::npos) return malformed;
        out << dxml.substr(0, self_close) << ">" << anchor_xml << "</xdr:wsDr>";
    }
    if (!out.good()) return budget;
    return upsert_part_bytes(doc, parts, drawing_uri, kDrawingContentType, out.text(), cancel);
}

uint32_t next_drawing_nv_id(Text dxml) noexcept {
    uint32_t max_id = 1;
    std::size_t pos = 0;
    while ((pos = dxml.find("cNvPr id=\"", pos)) != Text::npos) {
        pos += 10;
        std::size_t end = pos;
        while (end < dxml.size() && dxml[end] >= '0' && dxml[end] <= '9') ++end;
        unsigned v = 0;
        if (end > pos && number(dxml.substr(pos, end - pos), v) && v > max_id) max_id = v;
        pos = end;
    }
    return max_id + 1u;
}

void encode_base64(Bytes src, Writer& w) noexcept {
    static constexpr char kTab[65] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const auto* p = reinterpret_cast<const unsigned char*>(src.data());
    const std::size_t n = src.size();
    char chunk[4];
    for (std::size_t i = 0; i < n; i += 3) {
        const uint32_t a = p[i];
        const uint32_t b = (i + 1 < n) ? p[i + 1] : 0u;
        const uint32_t c = (i + 2 < n) ? p[i + 2] : 0u;
        const uint32_t v = (a << 16) | (b << 8) | c;
        chunk[0] = kTab[(v >> 18) & 0x3Fu];
        chunk[1] = kTab[(v >> 12) & 0x3Fu];
        chunk[2] = (i + 1 < n) ? kTab[(v >> 6) & 0x3Fu] : '=';
        chunk[3] = (i + 2 < n) ? kTab[v & 0x3Fu] : '=';
        w << Text(chunk, 4);
    }
}

} // namespace ox::sheet::media

namespace ox {

auto Document::add_sheet_image(HybridTxEngine* writer, Text locator,
                               const SheetAddImageOptions& opt) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::media;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (opt.source_resource.empty()) return invalid;

    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    SlabArena arena(env.memory, Budget::staging);
    auto resolve_media = [&](Text src) noexcept -> Expected<Text> {
        Text trimmed = src;
        if (!trimmed.empty() && trimmed[0] == '/') trimmed.remove_prefix(1);
        if (parts_->find(trimmed)) {
            auto k = keep(arena, trimmed);
            if (!k) return std::unexpected(k.error());
            return *k;
        }
        // Fallback: try registering as a local file path via add_image_resource.
        AddImageOptions iopt{};
        iopt.has_path = true;
        iopt.path = src;
        AddImageResult ires{};
        if (auto r = add_image_resource(writer, iopt, ires, cancel); !r) return std::unexpected(r.error());
        auto k = keep(arena, ires.uri.text());
        if (!k) return std::unexpected(k.error());
        return *k;
    };

    auto media_uri = resolve_media(opt.source_resource);
    if (!media_uri) return std::unexpected(media_uri.error());

    Text svg_uri;
    if (!opt.svg_source_resource.empty()) {
        auto sr = resolve_media(opt.svg_source_resource);
        if (!sr) return std::unexpected(sr.error());
        svg_uri = *sr;
    }

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    Text drawing_uri;
    if (auto r = ensure_worksheet_drawing_part(*this, writer, parts_, ws, arena, drawing_uri, cancel); !r) {
        return std::unexpected(r.error());
    }

    auto make_drawing_rel_target = [&](Text part_uri) noexcept -> Expected<Text> {
        Writer tw(env);
        if (part_uri.starts_with("xl/")) {
            tw << "../" << part_uri.substr(3);
        } else {
            tw << "/" << part_uri;
        }
        if (!tw.good()) return budget;
        auto k = keep(arena, tw.text());
        if (!k) return std::unexpected(k.error());
        return *k;
    };

    auto rel_tgt = make_drawing_rel_target(*media_uri);
    if (!rel_tgt) return std::unexpected(rel_tgt.error());
    Text rid;
    if (auto r = append_relationship(*this, parts_, arena, drawing_uri, kImageRelType, *rel_tgt, rid, cancel); !r) {
        return std::unexpected(r.error());
    }

    Text svg_rid;
    if (!svg_uri.empty()) {
        auto stgt = make_drawing_rel_target(svg_uri);
        if (!stgt) return std::unexpected(stgt.error());
        if (auto r = append_relationship(*this, parts_, arena, drawing_uri, kImageRelType, *stgt, svg_rid, cancel); !r) {
            return std::unexpected(r.error());
        }
    }

    auto dblob = part(drawing_uri, cancel);
    if (!dblob) return std::unexpected(dblob.error());
    const uint32_t nv_id = next_drawing_nv_id(dblob->text());
    const SheetDrawingAnchor a = opt.anchor;
    const uint32_t fc = a.has_anchor ? a.from_col : 0u;
    const uint32_t fr = a.has_anchor ? a.from_row : 0u;
    const uint32_t tc = a.has_anchor ? a.to_col : (fc + 4u);
    const uint32_t tr = a.has_anchor ? a.to_row : (fr + 8u);

    Writer aw(env);
    aw << "<xdr:twoCellAnchor>"
       << "<xdr:from><xdr:col>" << fc << "</xdr:col><xdr:colOff>" << a.from_col_off
       << "</xdr:colOff><xdr:row>" << fr << "</xdr:row><xdr:rowOff>" << a.from_row_off << "</xdr:rowOff></xdr:from>"
       << "<xdr:to><xdr:col>" << tc << "</xdr:col><xdr:colOff>" << a.to_col_off
       << "</xdr:colOff><xdr:row>" << tr << "</xdr:row><xdr:rowOff>" << a.to_row_off << "</xdr:rowOff></xdr:to>"
       << "<xdr:pic><xdr:nvPicPr><xdr:cNvPr id=\"" << nv_id << "\" name=\"";
    if (!opt.name.empty()) {
        write_xml_escaped(aw, opt.name);
    } else {
        aw << "Picture " << nv_id;
    }
    aw << "\"";
    if (!opt.alt_text.empty()) {
        aw << " descr=\"";
        write_xml_escaped(aw, opt.alt_text);
        aw << "\"";
    }
    aw << "/><xdr:cNvPicPr><a:picLocks noChangeAspect=\"1\"/></xdr:cNvPicPr></xdr:nvPicPr>"
       << "<xdr:blipFill><a:blip r:embed=\"" << rid << "\"";
    if (!svg_rid.empty()) {
        aw << "><a:extLst><a:ext uri=\"{96DAC541-7B7A-43D3-8B79-37D633B846F1}\">"
           << "<asvg:svgBlip xmlns:asvg=\"" << kSvgNs << "\" r:embed=\"" << svg_rid << "\"/>"
           << "</a:ext></a:extLst></a:blip>";
    } else {
        aw << "/>";
    }
    aw << "<a:stretch><a:fillRect/></a:stretch></xdr:blipFill>"
       << "<xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></a:xfrm>"
       << "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></xdr:spPr></xdr:pic>"
       << "<xdr:clientData/></xdr:twoCellAnchor>";
    if (!aw.good()) return budget;
    if (auto r = append_anchor_to_drawing(*this, parts_, drawing_uri, aw.text(), cancel); !r) {
        return std::unexpected(r.error());
    }
    ++revision;
    return 1u;
}

auto Document::extract_sheet_images(Text image_id, uint8_t action,
                                    SheetExtractImagesResult& out) const noexcept -> Expected<void> {
    using namespace sheet;
    using namespace sheet::media;
    if (cancel.requested()) return cancelled;
    if (!packaged() || !parts_) return stale;
    if (action > 1) return invalid;

    const bool want_data = (action == 1);
    const std::size_t n = parts_->items.size();
    uint32_t media_ordinal = 0;

    for (std::size_t i = 0; i < n; ++i) {
        const auto& item = parts_->items[i];
        const Text uri = item.name.text();
        const Text mime = item.type.text();
        const bool is_media = uri.starts_with("xl/media/") || mime.starts_with("image/");
        if (!is_media) continue;
        ++media_ordinal;

        const auto slash = uri.rfind('/');
        const Text base = (slash == Text::npos) ? uri : uri.substr(slash + 1);

        if (!image_id.empty()) {
            char ord_buf[16];
            const int on = std::snprintf(ord_buf, sizeof(ord_buf), "%u", media_ordinal);
            const Text ord_txt(ord_buf, static_cast<std::size_t>(on));
            Text trimmed_req = image_id;
            if (trimmed_req.starts_with("/")) trimmed_req.remove_prefix(1);
            if (!eq_ascii(uri, trimmed_req) && !eq_ascii(base, trimmed_req) && trimmed_req != ord_txt) {
                continue;
            }
        }

        auto blob = item.materialize_unindexed(env.blobs, cancel);
        if (!blob) return std::unexpected(blob.error());
        const Sha256Hex sha = opc::digest(blob->bytes());

        SheetExtractedImageInfo info{};
        auto ik = keep(out.strings, base);
        auto uk = keep(out.strings, uri);
        auto mk = keep(out.strings, mime);
        auto sk = keep(out.strings, Text(sha.data(), sha.size()));
        if (!ik || !uk || !mk || !sk) return budget;
        info.id = *ik;
        info.uri = *uk;
        info.mime_type = *mk;
        info.sha256 = *sk;
        info.size_bytes = blob->bytes().size();

        if (want_data) {
            Writer bw(env);
            encode_base64(blob->bytes(), bw);
            if (!bw.good()) return budget;
            auto bk = keep(out.strings, bw.text());
            if (!bk) return std::unexpected(bk.error());
            info.base64 = *bk;
        }
        if (!out.images.push(info)) return budget;
    }

    if (!image_id.empty() && out.images.size() == 0) return stale;
    return {};
}

} // namespace ox
