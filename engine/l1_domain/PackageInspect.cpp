/**
 * @file PackageInspect.cpp
 * @brief Package part listing, XML part inspection/replacement, and package copy/export.
 */

#include "ox/Engine.hpp"
#include "ox/Package.hpp"
#include "tx/PackageRoot.hpp"
#if OPENXML_ENABLE_SHEET
#include "tx/SheetPools.hpp"
#include "sheet/Worksheet.hpp"
#include "XmlWriter.hpp"
#endif

#include <cstring>

namespace ox {
namespace {

inline char ascii_lower(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (ascii_lower(a[i]) != ascii_lower(b[i])) return false;
    }
    return true;
}

bool starts_with_ascii(Text s, Text prefix) noexcept {
    return s.size() >= prefix.size() && eq_ascii(s.substr(0, prefix.size()), prefix);
}

bool ends_with_ascii(Text s, Text suffix) noexcept {
    return s.size() >= suffix.size() && eq_ascii(s.substr(s.size() - suffix.size()), suffix);
}

bool contains_ascii(Text haystack, Text needle) noexcept {
    if (needle.empty()) return true;
    if (needle.size() > haystack.size()) return false;
    for (std::size_t i = 0; i + needle.size() <= haystack.size(); ++i) {
        if (eq_ascii(haystack.substr(i, needle.size()), needle)) return true;
    }
    return false;
}

Text strip_leading_slash(Text s) noexcept {
    while (!s.empty() && s.front() == '/') s.remove_prefix(1);
    return s;
}

bool is_xml_part(Text key, Text mime) noexcept {
    return mime.ends_with("+xml") || mime == "application/xml" || mime == "text/xml" ||
           ends_with_ascii(key, ".xml") || ends_with_ascii(key, ".rels");
}

bool is_opc_metadata_part(Text key, Text mime) noexcept {
    const Text norm = strip_leading_slash(key);
    if (eq_ascii(norm, "[Content_Types].xml") || eq_ascii(norm, "_rels/.rels")) return true;
    if (ends_with_ascii(norm, ".rels")) return true;
    if (contains_ascii(norm, "/_rels/")) return true;
    if (ends_with_ascii(mime, ".relationships+xml")) return true;
    return false;
}

bool is_hex64(Text s) noexcept {
    if (s.size() != 64) return false;
    for (char c : s) {
        const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        if (!ok) return false;
    }
    return true;
}

uint64_t part_uncompressed_size(const opc::Part& part) noexcept {
    if (const auto* frame = std::get_if<opc::RawCompressed>(&part.content)) return frame->plain;
    if (const auto* raw = std::get_if<opc::RawBytes>(&part.content)) return raw->bytes.bytes().size();
    if (const auto* dom = std::get_if<opc::L0CompactDom>(&part.content)) return dom->xml.bytes().size();
    if (const auto* ir = std::get_if<opc::L1DirectIR>(&part.content)) return ir->xml.bytes().size();
    return 0;
}

std::size_t utf8_safe_prefix(Text s, std::size_t limit) noexcept {
    if (limit >= s.size()) return s.size();
    std::size_t n = limit;
    while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0u) == 0x80u) --n;
    return n;
}

auto encode_base64(Environment& env, Bytes input, Cancel token) noexcept -> Expected<Blob> {
    static constexpr char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const std::size_t out_len = ((input.size() + 2u) / 3u) * 4u;
    if (out_len == 0) return Blob{};
    return env.blobs.assemble(out_len, [&](std::byte* dst) -> Expected<void> {
        char* out = reinterpret_cast<char*>(dst);
        const auto* src = reinterpret_cast<const unsigned char*>(input.data());
        std::size_t i = 0;
        std::size_t o = 0;
        while (i + 3u <= input.size()) {
            if ((i & 0x3FFFu) == 0 && token.requested())
                return std::unexpected(InternalError::Cancelled);
            const uint32_t v = (uint32_t(src[i]) << 16) | (uint32_t(src[i + 1]) << 8) | uint32_t(src[i + 2]);
            out[o++] = kAlphabet[(v >> 18) & 0x3Fu];
            out[o++] = kAlphabet[(v >> 12) & 0x3Fu];
            out[o++] = kAlphabet[(v >> 6) & 0x3Fu];
            out[o++] = kAlphabet[v & 0x3Fu];
            i += 3u;
        }
        const std::size_t rem = input.size() - i;
        if (rem == 1u) {
            const uint32_t v = uint32_t(src[i]) << 16;
            out[o++] = kAlphabet[(v >> 18) & 0x3Fu];
            out[o++] = kAlphabet[(v >> 12) & 0x3Fu];
            out[o++] = '=';
            out[o++] = '=';
        } else if (rem == 2u) {
            const uint32_t v = (uint32_t(src[i]) << 16) | (uint32_t(src[i + 1]) << 8);
            out[o++] = kAlphabet[(v >> 18) & 0x3Fu];
            out[o++] = kAlphabet[(v >> 12) & 0x3Fu];
            out[o++] = kAlphabet[(v >> 6) & 0x3Fu];
            out[o++] = '=';
        }
        return {};
    });
}

} // namespace

auto Document::list_parts(Text prefix, Text content_type_contains, Vec<PartInfo>& out, Cancel token) const noexcept
    -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (!parts_) return {};
    const Text norm_prefix = strip_leading_slash(prefix);
    const std::size_t count = parts_->items.size();
    for (std::size_t i = 0; i < count; ++i) {
        if ((i & 0xFFu) == 0 && token.requested())
            return std::unexpected(InternalError::Cancelled);
        const auto& entry = parts_->items[i];
        const Text uri = entry.name.text();
        const Text mime = entry.type.text();
        if (!norm_prefix.empty() && !starts_with_ascii(strip_leading_slash(uri), norm_prefix)) continue;
        if (!content_type_contains.empty() && !contains_ascii(mime, content_type_contains)) continue;
        PartInfo info{};
        info.uri = uri;
        info.content_type = mime;
        info.size_bytes = part_uncompressed_size(entry);
        info.generation = entry.generation;
        info.compressed = std::holds_alternative<opc::RawCompressed>(entry.content);
        if (auto r = out.push(info); !r) return r;
    }
    return {};
}

auto Document::read_part_xml(Text uri, uint64_t max_bytes, PartXmlContent& out, Cancel token) const noexcept
    -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (uri.empty() || max_bytes == 0) return std::unexpected(InternalError::InvalidArgument);
    if (!parts_) return std::unexpected(InternalError::Stale);
    auto idx = parts_->find(uri);
    if (!idx) return std::unexpected(idx.error());
    const auto& entry = parts_->items[*idx];
    const Text key = entry.key.text();
    const Text mime = entry.type.text();
    if (!is_xml_part(key, mime)) return std::unexpected(InternalError::InvalidArgument);
    auto blob = entry.materialize_unindexed(env.blobs, token);
    if (!blob) return std::unexpected(blob.error());
    out.uri = entry.name;
    out.content_type = entry.type;
    out.sha256 = opc::digest(blob->bytes());
    out.total_bytes = blob->bytes().size();
    if (out.total_bytes > max_bytes) {
        const std::size_t keep = utf8_safe_prefix(blob->text(), static_cast<std::size_t>(max_bytes));
        auto slice = env.blobs.copy(blob->text().substr(0, keep), Budget::staging);
        if (!slice) return std::unexpected(slice.error());
        out.xml = std::move(*slice);
        out.truncated = true;
    } else {
        out.xml = std::move(*blob);
        out.truncated = false;
    }
    return {};
}

auto Document::write_part_xml(HybridTxEngine* writer, Text uri, Text xml, const WritePartXmlOptions& opts,
                              Cancel token) noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (uri.empty() || xml.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (!parts_) return std::unexpected(InternalError::Stale);
    if (parts_->refs.load(std::memory_order_acquire) != 1)
        return std::unexpected(InternalError::Conflict);
    if (opts.has_expected_sha256 && !is_hex64(opts.expected_sha256))
        return std::unexpected(InternalError::InvalidArgument);
    auto idx = parts_->find(uri);
    if (!idx) return std::unexpected(idx.error());
    const auto& entry = parts_->items[*idx];
    const Text key = entry.key.text();
    const Text mime = entry.type.text();
    if (fragment && key != "word/document.xml")
        return std::unexpected(InternalError::ReadOnly);
    if (is_opc_metadata_part(key, mime) && !opts.allow_opc_metadata)
        return std::unexpected(InternalError::ReadOnly);
    if (!is_xml_part(key, mime))
        return std::unexpected(InternalError::ReadOnly);
    if (opts.has_expected_sha256) {
        auto current = entry.materialize_unindexed(env.blobs, token);
        if (!current) return std::unexpected(current.error());
        const auto actual = opc::digest(current->bytes());
        if (!eq_ascii(Text(actual.data(), actual.size()), opts.expected_sha256))
            return std::unexpected(InternalError::Conflict);
    }
    return replace_external_xml(writer, *idx, xml, opts.validate, token);
}

auto Document::write_raw_xml(HybridTxEngine* writer, Text uri, Text xml, Cancel token) noexcept -> Expected<void> {
    if (xml.empty()) return std::unexpected(InternalError::InvalidArgument);
    auto index = writable_xml(uri);
    if (!index) return std::unexpected(index.error());
    return replace_external_xml(writer, *index, xml, false, token);
}

// External XML has no typed edit set. Stage any dependent parts in a fork
// before publishing one revision. Internal cache patches use write_xml and
// must never start a second invalidation pass.
auto Document::replace_external_xml(HybridTxEngine* writer, std::size_t index, Text xml, bool check,
                                    Cancel token) noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    bool multi = false, reset_pools = false;
#if OPENXML_ENABLE_SHEET
    const auto& entry = parts_->items[index];
    const auto key = strip_leading_slash(entry.key.text());
    bool global = eq_ascii(key, "xl/workbook.xml") || eq_ascii(key, "xl/_rels/workbook.xml.rels");
    bool shared_strings = eq_ascii(key, "xl/sharedStrings.xml");
    Text worksheet;
    SharedPage<sheet::WorkbookDirectory> page;
    if (!global && !shared_strings && (entry.type.text().ends_with(".worksheet+xml") ||
                    entry.type.text().ends_with(".sharedStrings+xml") ||
                    starts_with_ascii(key, "xl/worksheets/") || entry.type.text() == "application/xml")) {
        auto directory = sheet::WorkbookDirectory::acquire(*this, token);
        if (directory) {
            page = std::move(*directory);
            const auto& dir = *page.get();
            shared_strings = eq_ascii(key, dir.strings);
            for (std::size_t i = 0; i < dir.links.size(); ++i) {
                if (eq_ascii(key, dir.links[i].uri)) { worksheet = dir.links[i].uri; break; }
            }
        } else if (directory.error() != InternalError::Stale) return std::unexpected(directory.error());
    }
    multi = global || shared_strings || !worksheet.empty();
    reset_pools = pools_ && (multi || starts_with_ascii(key, "xl/"));
#endif
    if (!multi && !check && !reset_pools) return install_xml_at(writer, index, xml, token, XmlChange::General);

    Document candidate(env);
    candidate.cancel = token;
    if (auto r = candidate.copy_parts(*this); !r) return r;
#if OPENXML_ENABLE_SHEET
    Writer stripped(env);
    if (multi) {
        auto old = entry.materialize_unindexed(env.blobs, token);
        if (!old) return std::unexpected(old.error());
        if (old->text() == xml) {
            global = false;
            shared_strings = false;
        } else if (!worksheet.empty()) {
            if (auto r = sheet::invalidate_replaced_sheet(candidate, worksheet, old->text(), xml, stripped, token); !r)
                return r;
            if (stripped.size()) xml = stripped.text();
        }
    }
#endif
    if (auto r = candidate.install_xml_at(nullptr, index, xml, token, XmlChange::General); !r) return r;
#if OPENXML_ENABLE_SHEET
    if (global) {
        if (auto r = sheet::invalidate_all_formula_caches(candidate, token); !r) return r;
    } else if (shared_strings) {
        if (auto r = sheet::invalidate_shared_string_caches(candidate, token); !r) return r;
    }
#endif
    if (check) {
        ValidationReport report{};
        if (auto r = candidate.validate(report, token); !r) return r;
        if (report.introduced) return std::unexpected(InternalError::Validation);
    }
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (writer) {
        if (auto r = multi ? writer->before_structural(*this, token) : writer->before_replace(*this, index, token); !r)
            return r;
    }
    std::swap(parts_, candidate.parts_);
#if OPENXML_ENABLE_SHEET
    if (reset_pools) {
        pools_->release();
        pools_ = nullptr;
    }
#endif
    ++revision;
    return {};
}

void PreparedCopy::Release::operator()(opc::ZipPlan* plan) const noexcept {
    if (!plan) return;
    auto& memory = plan->memory;
    std::destroy_at(plan);
    memory.release(Budget::staging, plan, sizeof(opc::ZipPlan));
}

auto Document::prepare_copy_package(Text path, bool has_path, bool output_memory,
                                    CopyPackageResult& out, PreparedCopy& prepared, Cancel token) const noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (!has_path && !output_memory) return std::unexpected(InternalError::InvalidArgument);
    if (has_path && path.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (!parts_) return std::unexpected(InternalError::InvalidArgument);

    out.part_count = part_count();
    out.written = false;
    if (!output_memory) {
        // Keep only encoded frames and offsets until the caller has reserved
        // its result handle. No disk I/O is allowed before that point.
        auto mem = env.memory.allocate(Budget::staging, sizeof(opc::ZipPlan));
        if (!mem) return std::unexpected(mem.error());
        prepared.plan.reset(std::construct_at(static_cast<opc::ZipPlan*>(*mem), env.memory));
        if (auto r = parts_->plan_zip(*prepared.plan, token); !r) return r;
        // Reserve 64 hex bytes; publish_copy_file hashes in one pass while streaming to disk.
        out.sha256.fill('0');
        out.byte_length = prepared.plan->size();
        return {};
    }
    auto zip = save_zip(token);
    if (!zip) return std::unexpected(zip.error());
    out.sha256 = opc::digest(zip->bytes());
    out.byte_length = zip->bytes().size();
    auto b64 = encode_base64(env, zip->bytes(), token);
    if (!b64) return std::unexpected(b64.error());
    out.base64 = std::move(*b64);
    prepared.bytes = std::move(*zip);
    return {};
}

auto Document::publish_copy_file(Text path, bool overwrite, const PreparedCopy& prepared,
                                 Sha256Hex& sha256, Cancel token) const noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    const auto outcome = prepared.plan ? opc::write_file(path, overwrite, *prepared.plan, sha256, token)
                                       : write_file(path, overwrite, prepared.bytes.bytes(), sha256);
    if (outcome == FileOutcome::Failed && token.requested()) return std::unexpected(InternalError::Cancelled);
    if (outcome == FileOutcome::Conflict) return std::unexpected(InternalError::Conflict);
    if (outcome != FileOutcome::Published) return std::unexpected(InternalError::InvalidArgument);
    return {};
}

auto Document::copy_package(Text path, bool has_path, bool overwrite, bool output_memory,
                            CopyPackageResult& out, Cancel token) const noexcept -> Expected<void> {
    PreparedCopy zip;
    if (auto r = prepare_copy_package(path, has_path, output_memory, out, zip, token); !r) return r;
    if (has_path) {
        if (auto r = publish_copy_file(path, overwrite, zip, out.sha256, token); !r) return r;
        out.written = true;
    }
    return {};
}

} // namespace ox
