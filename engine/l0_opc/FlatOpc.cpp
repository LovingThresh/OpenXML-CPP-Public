#include "XmlText.hpp"

namespace ox::opc {
namespace {
constexpr Text alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
constexpr Text manifest_marker = "<?ox-manifest ";
constexpr Text declaration_marker = "<?ox-prolog ";

auto encode(Output& dest, Text data, Cancel token) noexcept -> Expected<void> {
    for (std::size_t i = 0; i < data.size(); i += 3) {
        if (token.requested()) return cancelled;
        unsigned n = static_cast<unsigned char>(data[i]) << 16;
        if (i+1 < data.size()) n |= static_cast<unsigned char>(data[i+1]) << 8;
        if (i+2 < data.size()) n |= static_cast<unsigned char>(data[i+2]);
        char block[] = {alphabet[n>>18], alphabet[(n>>12)&63],
                        i+1 < data.size() ? alphabet[(n>>6)&63] : '=',
                        i+2 < data.size() ? alphabet[n&63] : '='};
        dest << Text(block, 4);
        if (!dest.good) return exceeded;
    }
    return {};
}

auto decode(Output& dest, Text encoded, Cancel token) noexcept -> Expected<void> {
    unsigned bits = 0, count = 0, pad = 0;
    bool finished = false;
    for (char c : encoded) {
        if (whitespace.find(c) != Text::npos) continue;
        if (token.requested()) return cancelled;
        if (finished) return invalid_xml;
        bits <<= 6;
        if (c == '=') {
            if (count < 2) return invalid_xml;
            ++pad;
        } else {
            auto digit = alphabet.find(c);
            if (digit == Text::npos || pad) return invalid_xml;
            bits |= static_cast<unsigned>(digit);
        }
        if (++count == 4) {
            if ((pad == 1 && (bits & 255)) || (pad == 2 && (bits & 65535))) return invalid_xml;
            char bytes[] = {char(bits>>16), char(bits>>8), char(bits)};
            dest << Text(bytes, 3-pad);
            if (!dest.good) return exceeded;
            if (dest.buf.size() > Limits{}.max_part_bytes) return unsafe;
            finished = pad != 0;
            bits = count = 0;
        }
    }
    if (count) return invalid_xml;
    return {};
}

// XML declarations cannot appear inside pkg:xmlData. Preserve them, along
// with the optional exact ZIP manifest, as ignorable processing instructions.
// The restored payload is always parsed and checked independently.
auto restore(Output& out, Text& src, Text marker, Cancel token) noexcept -> Expected<void> {
    src.remove_prefix(marker.size());
    auto end = src.find("?>");
    if (end == Text::npos) return invalid_xml;
    if (auto r = decode(out, src.substr(0,end), token); !r) return r;
    src.remove_prefix(end+2);
    return {};
}

auto xml(Output& out, Text bytes, Cancel token) noexcept -> Expected<void> {
    std::size_t prefix = bytes.starts_with("\xef\xbb\xbf") ? 3 : 0;
    if (bytes.substr(prefix).starts_with("<?xml") && bytes.size() > prefix+5 &&
        whitespace.find(bytes[prefix+5]) != Text::npos) {
        auto end = bytes.find("?>", prefix);
        if (end == Text::npos) return invalid_xml;
        prefix = end+2;
    }
    if (prefix || bytes.starts_with(declaration_marker)) {
        out << declaration_marker;
        if (auto r = encode(out, bytes.substr(0,prefix), token); !r) return r;
        out << "?>";
    }
    out << bytes.substr(prefix);
    return out.good ? Expected<void>{} : exceeded;
}

// Catch an undeclared namespace inherited from a package wrapper. Only xmlns
// attributes are copied, with inner declarations taking precedence.
struct Declaration { Text name, raw; };
auto declarations(Vec<Declaration>& list, Text tag) noexcept -> Expected<void> {
    std::size_t pos = tag.find_first_of(whitespace);
    if (pos == Text::npos) return {};
    while (pos < tag.size()) {
        pos = tag.find_first_not_of(whitespace, pos);
        if (pos == Text::npos || tag[pos] == '>' || tag[pos] == '/') break;
        auto end = tag.find_first_of("= \r\t\n", pos);
        auto q = tag.find_first_of("\"'", end);
        if (q == Text::npos) return invalid_xml;
        auto close = tag.find(tag[q], q+1);
        if (close == Text::npos) return invalid_xml;
        auto key = tag.substr(pos, end-pos);
        if (key == "xmlns" || key.starts_with("xmlns:")) {
            if (!list.push({key, tag.substr(pos, close+1-pos)})) return exceeded;
        }
        pos = close+1;
    }
    return {};
}

auto unpack_xml(BlobStore& store, Text src, Text root, const std::array<Text,3>& wrappers, Cancel token)
    noexcept -> Expected<Blob> {
    Output out(store.memory);
    if (src.starts_with(declaration_marker)) {
        if (auto r = restore(out, src, declaration_marker, token); !r) return std::unexpected(r.error());
        auto prolog = out.text();
        if (prolog.starts_with("\xef\xbb\xbf")) prolog.remove_prefix(3);
        if (!prolog.empty() && (!prolog.starts_with("<?xml") || prolog.find("?>")+2 != prolog.size()))
            return invalid_xml;
    }
    if (root.empty() || root.data() < src.data()) return invalid_xml;
    // The host may put namespace declarations on pkg:package or pkg:part.
    Vec<Declaration> list(store.memory, Budget::staging);
    if (auto r = declarations(list, root); !r) return std::unexpected(r.error());
    auto local = list.size();
    for (auto i = wrappers.size(); i; --i)
        if (auto r = declarations(list, wrappers[i-1]); !r) return std::unexpected(r.error());
    auto split = static_cast<std::size_t>(root.data()-src.data()) + root.size() - (root.ends_with("/>") ? 2 : 1);
    out << src.substr(0, split);
    auto prefix_used = [&](Text prefix) noexcept -> bool {
        auto at = src.find(prefix);
        while (at != Text::npos) {
            // A single-letter prefix such as p must not match the p in
            // a URI scheme (http:). Only consider whole QName prefixes.
            auto before = at ? src[at-1] : ' ';
            if ((whitespace.find(before) != Text::npos || before == '<' || before == '/' ||
                 before == '\'' || before == '"') &&
                at + prefix.size() < src.size() && src[at+prefix.size()] == ':') return true;
            at = src.find(prefix, at+1);
        }
        // Markup Compatibility attributes carry bare whitespace-separated prefix tokens.
        for (const Text attr_local : {Text("Ignorable"), Text("MustUnderstand")}) {
            std::size_t pos = 0;
            while (pos < src.size()) {
                const auto hit = src.find(attr_local, pos);
                if (hit == Text::npos) break;
                pos = hit + attr_local.size();
                if (hit == 0) continue;
                const char prev = src[hit - 1];
                if (prev != ':' && whitespace.find(prev) == Text::npos) continue;
                std::size_t p = pos;
                while (p < src.size() && whitespace.find(src[p]) != Text::npos) ++p;
                if (p >= src.size() || src[p] != '=') continue;
                ++p;
                while (p < src.size() && whitespace.find(src[p]) != Text::npos) ++p;
                if (p >= src.size() || (src[p] != '"' && src[p] != '\'')) continue;
                const char quote = src[p++];
                const auto end_q = src.find(quote, p);
                if (end_q == Text::npos) break;
                Text list_val = src.substr(p, end_q - p);
                while (!list_val.empty()) {
                    const auto ws = list_val.find_first_not_of(whitespace);
                    if (ws == Text::npos) break;
                    list_val.remove_prefix(ws);
                    const auto sep = list_val.find_first_of(whitespace);
                    const Text tok = sep == Text::npos ? list_val : list_val.substr(0, sep);
                    if (tok == prefix) return true;
                    if (sep == Text::npos) break;
                    list_val.remove_prefix(sep);
                }
                pos = end_q + 1;
            }
        }
        return false;
    };
    for (auto i = local; i < list.size(); ++i) {
        auto d = list[i];
        if (d.name.starts_with("xmlns:")) {
            if (!prefix_used(d.name.substr(6))) continue;
        }
        bool shadowed = false;
        for (std::size_t j = 0; j < i; ++j) if (list[j].name == d.name) { shadowed = true; break; }
        if (!shadowed) out << " " << d.raw;
    }
    out << src.substr(split);
    if (!out.good) return exceeded;
    XmlPull check;
    if (auto r = check.open(store.memory, out.text(), {.cancel=token}); !r) return std::unexpected(r.error());
    for (;;) {
        auto e = check.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Event::Kind::Finished) break;
    }
    return out.freeze(store);
}
} // namespace

auto Parts::open_flat(Text flat, Cancel token) noexcept -> Expected<void> {
    Parts next(store);
    XmlPull pull;
    if (auto r = pull.open(store.memory, flat, {.max_part_bytes=Limits{}.max_total_bytes, .cancel=token}); !r) return r;
    Output manifest(store.memory), preserved(store.memory);
    manifest << "<Types xmlns=\"" << types_ns << "\">";
    std::array<Text,3> wrappers{};
    Blob name, type;
    Text root;
    const char* start{};
    bool binary{}, have_data{};
    std::size_t total{};
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        auto& e = *ev;
        if (e.kind == Event::Kind::Finished) break;
        if (e.kind == Event::Kind::Text) {
            if (e.depth < 3 && e.bytes.find_first_not_of(whitespace) != Text::npos) return invalid_xml;
            continue;
        }
        if (e.depth > 3) {
            if (binary) return invalid_xml;
            if (e.depth == 4 && e.kind == Event::Kind::Start) {
                if (!root.empty()) return invalid_xml;
                root = e.bytes;
            }
            continue;
        }
        if (e.kind == Event::Kind::Start) {
            if (e.ns() != package_ns) return invalid_xml;
            wrappers[e.depth-1] = e.bytes;
            if (e.depth == 1) {
                if (e.local() != "package") return invalid_xml;
                auto tail = flat.substr(e.bytes.data()+e.bytes.size()-flat.data());
                if (tail.starts_with(manifest_marker)) {
                    if (auto r = restore(preserved, tail, manifest_marker, token); !r) return r;
                }
            } else if (e.depth == 2) {
                if (e.local() != "part") return invalid_xml;
                constexpr Text prefix = "http://schemas.microsoft.com/office/2006/xmlPackage\x1f";
                Text uri, mime;
                for (auto [k,v] : e.attributes) if (k.starts_with(prefix)) {
                    if (k.substr(prefix.size()) == "name") uri = v;
                    if (k.substr(prefix.size()) == "contentType") mime = v;
                }
                if (!uri.starts_with('/') || uri.size() < 2 || uri.size() > UINT16_MAX ||
                    (!xml_type(mime) && !binary_type(mime)) || mime.find_first_of(whitespace) != Text::npos)
                    return invalid_xml;
                auto key = store.copy(uri.substr(1)), content_type = store.copy(mime);
                if (!key || !content_type) return exceeded;
                name = std::move(*key);
                type = std::move(*content_type);
                have_data = false;
                manifest << "<Override PartName=\"";
                manifest.quoted(uri) << "\" ContentType=\"";
                manifest.quoted(mime) << "\"/>";
                if (!manifest.good) return exceeded;
            } else {
                if (have_data || (e.local() != "binaryData" && e.local() != "xmlData")) return invalid_xml;
                binary = e.local() == "binaryData";
                if (binary == xml_type(type.text())) return invalid_xml;
                root = {};
                start = e.bytes.data()+e.bytes.size();
            }
        } else if (e.depth == 3) {
            Text payload(start, static_cast<std::size_t>(e.bytes.data()-start));
            Expected<Blob> part = invalid_xml;
            if (binary) {
                Output decoded(store.memory);
                if (auto r = decode(decoded, payload, token); !r) return r;
                part = decoded.freeze(store);
            } else {
                // Our preserved ZIP manifest accompanies self-contained parts.
                // Text containing "pkg:" must not change their namespace scope.
                auto context = preserved.text().empty() ? wrappers : std::array<Text,3>{};
                part = unpack_xml(store, payload, root, context, token);
            }
            if (!part) return std::unexpected(part.error());
            total += part->bytes().size();
            if (total > Limits{}.max_total_bytes) return unsafe;
            if (auto r = next.add_baseline(name.text(), type, RawBytes{std::move(*part)}); !r) return r;
            have_data = true;
        } else if (e.depth == 2 && !have_data) return invalid_xml;
    }
    if (!next.items.size()) return invalid_xml;
    manifest << "</Types>";
    auto source = preserved.text().empty() ? manifest.freeze(store) : preserved.freeze(store);
    if (!source) return std::unexpected(source.error());
    if (auto r = next.add_baseline(types_name, {}, RawBytes{std::move(*source)}); !r) return r;
    if (auto r = next.bind_types(token); !r) return r;
    items = std::move(next.items);
    return {};
}

auto Parts::save_flat(Cancel token) const noexcept -> Expected<Blob> {
    auto manifest = find(types_name);
    if (!manifest) return std::unexpected(manifest.error());
    auto types = items[*manifest].materialize(store, token);
    if (!types) return std::unexpected(types.error());
    Output out(store.memory);
    out << "<pkg:package xmlns:pkg=\"" << package_ns << "\">" << manifest_marker;
    if (auto r = encode(out, types->text(), token); !r) return std::unexpected(r.error());
    out << "?>";
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i == *manifest) continue;
        auto& p = items[i];
        if (!p.type) return invalid_xml;
        auto bytes = p.materialize(store, token);
        if (!bytes) return std::unexpected(bytes.error());
        out << "<pkg:part pkg:name=\"/";
        out.quoted(p.name.text()) << "\" pkg:contentType=\"";
        out.quoted(p.type.text()) << "\">";
        if (xml_type(p.type.text())) {
            out << "<pkg:xmlData>";
            if (auto r = xml(out, bytes->text(), token); !r) return std::unexpected(r.error());
            out << "</pkg:xmlData>";
        } else {
            out << "<pkg:binaryData>";
            if (auto r = encode(out, bytes->text(), token); !r) return std::unexpected(r.error());
            out << "</pkg:binaryData>";
        }
        out << "</pkg:part>";
        if (!out.good) return exceeded;
    }
    out << "</pkg:package>";
    return out.freeze(store);
}
} // namespace ox::opc
