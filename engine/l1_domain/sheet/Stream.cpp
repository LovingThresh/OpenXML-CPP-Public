/**
 * @file Stream.cpp
 * @brief Chunked streaming XLSX writer and bounded-memory streaming XLSX reader.
 */

#include "Worksheet.hpp"
#include "SharedStringCounts.hpp"
#include "../XmlWriter.hpp"

#include <openxml/compat/Charconv.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ox {
namespace {
using namespace sheet;
using Event = opc::Event;
using Kind = Event::Kind;

constexpr uint64_t kDefaultMaxArchiveBytes = 64u << 20;
constexpr std::size_t kStreamChunkBytes = 64u * 1024u;
constexpr std::size_t kStreamFlushThreshold = 32u * 1024u;

constexpr Text kSsNsTrans = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
constexpr Text kSsNsStrict = "http://purl.oclc.org/ooxml/spreadsheetml/main";
constexpr Text kRelPkgNs = "http://schemas.openxmlformats.org/package/2006/relationships";
constexpr Text kOfficeRelTrans = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
constexpr Text kOfficeRelStrict = "http://purl.oclc.org/ooxml/officeDocument/relationships";

bool is_ss_ns(Text ns) noexcept {
    return ns == kSsNsTrans || ns == kSsNsStrict;
}

char ascii_lower(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (ascii_lower(a[i]) != ascii_lower(b[i])) return false;
    }
    return true;
}

bool find_expat_attr(const char* const* atts, Text expected_ns, Text expected_local, Text& out) noexcept {
    out = {};
    if (!atts) return false;
    for (std::size_t i = 0; atts[i] && atts[i + 1]; i += 2) {
        const Text raw_k(atts[i]);
        const std::size_t sep = raw_k.find('\x1f');
        Text ns, local;
        if (sep == Text::npos) {
            local = raw_k;
        } else {
            ns = raw_k.substr(0, sep);
            local = raw_k.substr(sep + 1u);
        }
        if (ns == expected_ns && local == expected_local) {
            out = Text(atts[i + 1]);
            return true;
        }
    }
    return false;
}

bool resolve_xl_target(Text base_dir, Text target, String& out_entry) noexcept {
    if (target.empty()) return false;
    out_entry.clear();
    if (target.front() == '/') {
        target.remove_prefix(1);
        return static_cast<bool>(out_entry.append(target.data(), target.size()));
    }
    if (target.starts_with("./")) target.remove_prefix(2);
    if (target.starts_with("../")) {
        target.remove_prefix(3);
        return !target.empty() && static_cast<bool>(out_entry.append(target.data(), target.size()));
    }
    if (!base_dir.empty() && !target.starts_with(base_dir)) {
        if (!out_entry.append(base_dir.data(), base_dir.size())) return false;
    }
    return static_cast<bool>(out_entry.append(target.data(), target.size()));
}

void write_ref_into(Writer& out, unsigned row0, unsigned col0) noexcept {
    char letters[3];
    unsigned n = 3;
    for (++col0; col0; col0 /= 26) {
        --col0;
        letters[--n] = static_cast<char>('A' + col0 % 26);
    }
    out << Text(letters + n, 3 - n) << row0 + 1;
}

struct ChunkedZipEntry {
    opc::StreamZipWriter& zip;
    Writer writer;
    Cancel cancel;

    ChunkedZipEntry(Environment& env, opc::StreamZipWriter& z, Cancel c) noexcept
        : zip(z), writer(env), cancel(c) {}

    auto begin(Text uri) noexcept -> Expected<void> {
        writer.clear();
        return zip.begin_entry(uri, cancel);
    }

    auto flush(bool force) noexcept -> Expected<void> {
        if (!writer.good()) return budget;
        if (!force && writer.size() < kStreamFlushThreshold) return {};
        if (writer.size() > 0) {
            if (auto r = zip.write(writer.text(), cancel); !r) return r;
            writer.clear();
        }
        return {};
    }

    auto end() noexcept -> Expected<void> {
        if (auto r = flush(true); !r) return r;
        return zip.end_entry(cancel);
    }
};

struct SharedText {
    const char* data{};
    uint32_t length{};
    uint32_t offset{UINT32_MAX};
};

auto load_stream_sst(Environment& env, opc::StreamZipReader& szip, Text sst_uri, uint64_t max_sst_bytes,
                     SlabArena& arena, Vec<SharedText>& out, Cancel cancel) noexcept -> Expected<void> {
    if (sst_uri.empty()) return malformed;
    uint64_t declared = 0;
    if (!szip.entry_declared_bytes(sst_uri, declared)) return malformed;
    if (max_sst_bytes && declared > max_sst_bytes) return std::unexpected(InternalError::SecurityLimit);
    const uint64_t cap = max_sst_bytes ? max_sst_bytes : (2ULL << 30);
    if (auto r = szip.open_entry(sst_uri, cap, cancel); !r) return r;

    struct SstState {
        SlabArena& arena;
        Vec<SharedText>& out;
        String cur;
        opc::StreamXmlReader* reader{};
        uint64_t bytes_cap{};
        uint64_t total_bytes{};
        bool saw_sst{};
        bool saw_sst_end{};
        bool in_si{};
        bool in_r{};
        bool in_t{};
        unsigned rph_depth{};
    };
    SstState st{arena, out, String(env.memory, Budget::staging), nullptr,
                max_sst_bytes ? max_sst_bytes : (2ULL << 30)};

    opc::StreamXmlCallbacks cbs{};
    cbs.ctx = &st;
    cbs.on_start = [](void* raw, std::string_view ns, std::string_view local,
                      unsigned depth, const char* const*) noexcept {
        auto& s = *static_cast<SstState*>(raw);
        if (s.rph_depth || !is_ss_ns(ns)) return;
        if (depth == 0 && local == "sst") s.saw_sst = true;
        else if (depth == 1 && s.saw_sst && local == "si") {
            s.in_si = true; s.in_r = false; s.in_t = false; s.cur.clear();
        } else if (depth == 2 && s.in_si) {
            if (local == "t") s.in_t = true;
            else if (local == "r") s.in_r = true;
            else if (local == "rPh") s.rph_depth = depth + 1u;
        } else if (depth == 3 && s.in_r && local == "t") s.in_t = true;
    };
    cbs.on_end = [](void* raw, std::string_view ns, std::string_view local, unsigned depth) noexcept {
        auto& s = *static_cast<SstState*>(raw);
        if (s.rph_depth) { if (depth + 1u == s.rph_depth) s.rph_depth = 0; return; }
        if (!is_ss_ns(ns)) return;
        if (depth == 3 && s.in_r && local == "t") s.in_t = false;
        else if (depth == 2 && s.in_si) {
            if (local == "t") s.in_t = false;
            else if (local == "r") s.in_r = false;
        } else if (depth == 1 && s.in_si && local == "si") {
            const Text val = s.cur.size() ? Text(s.cur.data(), s.cur.size()) : Text{};
            auto saved = keep(s.arena, val);
            if (!saved) { s.reader->abort(saved.error()); return; }
            if (auto r = s.out.push({saved->data(), static_cast<uint32_t>(saved->size())}); !r) {
                s.reader->abort(r.error());
                return;
            }
            s.in_si = false;
        } else if (depth == 0 && s.saw_sst && local == "sst") s.saw_sst_end = true;
    };
    cbs.on_text = [](void* raw, std::string_view utf8, unsigned) noexcept {
        auto& s = *static_cast<SstState*>(raw);
        if (s.rph_depth || !s.in_t) return;
        if (utf8.size() > s.bytes_cap || s.total_bytes > s.bytes_cap - utf8.size() ||
            utf8.size() > UINT32_MAX - s.cur.size()) {
            s.reader->abort(InternalError::SecurityLimit);
            return;
        }
        s.total_bytes += utf8.size();
        if (!s.cur.append(utf8.data(), utf8.size())) {
            s.reader->abort(InternalError::BudgetExceeded);
        }
    };

    opc::StreamXmlReader sxml;
    st.reader = &sxml;
    const uint64_t xml_cap = max_sst_bytes ? std::min<uint64_t>(max_sst_bytes, UINT32_MAX) + (16ULL << 20)
                                            : (64ULL << 20);
    if (auto r = sxml.open(env.memory, cbs, xml_cap, 64u); !r) {
        szip.close_entry();
        return r;
    }
    Vec<char> buf(env.memory, Budget::staging);
    auto ptr = buf.append_uninitialized(kStreamChunkBytes);
    if (!ptr) { szip.close_entry(); return budget; }
    for (;;) {
        std::size_t got = 0;
        auto more = szip.read_chunk(buf.data(), buf.size(), got, cancel);
        if (!more) { szip.close_entry(); return std::unexpected(more.error()); }
        if (got > 0) {
            if (auto pr = sxml.parse_chunk(std::string_view(buf.data(), got), false, cancel); !pr) {
                szip.close_entry();
                return std::unexpected(pr.error());
            }
        }
        if (!*more) break;
    }
    if (auto pr = sxml.parse_chunk({}, true, cancel); !pr) {
        szip.close_entry();
        return std::unexpected(pr.error());
    }
    szip.close_entry();
    if (!st.saw_sst || !st.saw_sst_end || st.in_si || st.in_t) return malformed;
    return {};
}

} // namespace

struct SheetExport::Impl {
    EnvAllocator& memory;
    opc::StreamZipWriter zip;
    explicit Impl(EnvAllocator& allocator) noexcept : memory(allocator) {}
};

SheetExport::~SheetExport() {
    if (!impl_) return;
    auto& memory = impl_->memory;
    std::destroy_at(impl_);
    memory.release(Budget::staging, impl_, sizeof(Impl));
}

auto SheetExport::commit(Cancel token) noexcept -> Expected<void> {
    if (!impl_) return invalid;
    return impl_->zip.commit(token);
}

auto Document::stream_write_sheet(SheetExport& pending, Text path, Text string_storage, bool overwrite,
                                  std::span<const SheetStyleSpec> styles,
                                  std::span<const SheetStreamWriteSheet> sheets) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (path.empty() || sheets.empty()) return invalid;
    const bool use_shared = eq_ascii(string_storage, "shared");
    if (!string_storage.empty() && !eq_ascii(string_storage, "inline") && !use_shared) return invalid;

    // Pre-validate all sheet names, row/column monotonicity, bounds, and style IDs
    // before creating or touching the output file.
    SlabArena arena(env.memory, Budget::staging);
    Vec<uint32_t> style_xf_ids(env.memory, Budget::staging);
    String styles_xml(env.memory, Budget::staging);
    if (auto r = build_standalone_styles_xml(env, styles, style_xf_ids, styles_xml); !r)
        return std::unexpected(r.error());

    for (std::size_t s = 0; s < sheets.size(); ++s) {
        const auto& sh = sheets[s];
        if (sh.name.empty()) return invalid;
        for (std::size_t j = 0; j < s; ++j) {
            if (eq_ascii(sh.name, sheets[j].name)) return invalid;
        }
        if (sh.row_offsets.size() != sh.row_numbers.size() + 1) return invalid;
        uint32_t prev_row = 0;
        for (std::size_t r = 0; r < sh.row_numbers.size(); ++r) {
            if ((r & 0xFFu) == 0 && cancel.requested()) return cancelled;
            const uint32_t row1 = sh.row_numbers[r];
            if (row1 == 0 || row1 > max_rows || row1 <= prev_row) return invalid;
            prev_row = row1;
            const uint32_t start = sh.row_offsets[r];
            const uint32_t end = sh.row_offsets[r + 1];
            if (end < start || end > sh.cells.size() || end > sh.cell_cols.size()) return invalid;
            uint32_t prev_col = 0;
            for (uint32_t ci = start; ci < end; ++ci) {
                const uint32_t col1 = sh.cell_cols[ci];
                if (col1 == 0 || col1 > max_cols || col1 <= prev_col) return invalid;
                prev_col = col1;
                if (ci < sh.cell_style_ids.size() && sh.cell_style_ids[ci] != UINT32_MAX &&
                    sh.cell_style_ids[ci] >= style_xf_ids.size()) {
                    return invalid;
                }
            }
        }
    }

    if (pending.impl_) return invalid;
    auto storage = env.memory.allocate(Budget::staging, sizeof(SheetExport::Impl));
    if (!storage) return std::unexpected(storage.error());
    pending.impl_ = std::construct_at(static_cast<SheetExport::Impl*>(*storage), env.memory);
    auto& zip = pending.impl_->zip;
    if (auto r = zip.open(env.memory, path, /*compression_level=*/0, 0, 0, cancel, overwrite); !r) {
        return std::unexpected(r.error());
    }

    Vec<Text> shared_strings(env.memory, Budget::staging);
    SharedStringCounts counts;
    Vec<uint32_t> sst_buckets(env.memory, Budget::staging);
    auto hash_sst = [](Text s) noexcept -> uint64_t {
        uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h;
    };
    auto rehash_sst = [&](std::size_t new_cap) noexcept -> Expected<void> {
        Vec<uint32_t> next(env.memory, Budget::staging);
        if (!next.reserve(new_cap)) return budget;
        auto ptr = next.append_uninitialized(new_cap);
        if (!ptr) return budget;
        std::memset(*ptr, 0, new_cap * sizeof(uint32_t));
        const std::size_t mask = new_cap - 1u;
        for (std::size_t i = 0; i < shared_strings.size(); ++i) {
            std::size_t pos = static_cast<std::size_t>(hash_sst(shared_strings[i])) & mask;
            while (next[pos]) pos = (pos + 1u) & mask;
            next[pos] = static_cast<uint32_t>(i + 1u);
        }
        sst_buckets = std::move(next);
        return {};
    };
    auto intern_shared = [&](Text s) noexcept -> Expected<uint32_t> {
        const uint64_t h = hash_sst(s);
        if (sst_buckets.size() > 0) {
            const std::size_t mask = sst_buckets.size() - 1u;
            std::size_t pos = static_cast<std::size_t>(h) & mask;
            while (sst_buckets[pos]) {
                const uint32_t idx = sst_buckets[pos] - 1u;
                if (shared_strings[idx] == s) return idx;
                pos = (pos + 1u) & mask;
            }
        }
        if (sst_buckets.size() == 0 || (shared_strings.size() + 1u) * 10u >= sst_buckets.size() * 7u) {
            const std::size_t new_cap = sst_buckets.size() == 0 ? 64u : sst_buckets.size() * 2u;
            if (auto r = rehash_sst(new_cap); !r) return std::unexpected(r.error());
        }
        auto saved = keep(arena, s);
        if (!saved) return std::unexpected(saved.error());
        if (auto r = shared_strings.push(*saved); !r) return std::unexpected(r.error());
        const uint32_t new_idx = static_cast<uint32_t>(shared_strings.size() - 1u);
        const std::size_t mask = sst_buckets.size() - 1u;
        std::size_t pos = static_cast<std::size_t>(h) & mask;
        while (sst_buckets[pos]) pos = (pos + 1u) & mask;
        sst_buckets[pos] = new_idx + 1u;
        return new_idx;
    };

    ChunkedZipEntry out_entry(env, zip, cancel);
    uint32_t total_rows = 0;

    // Stream each worksheet XML directly into the ZIP without holding full sheet XML in memory.
    for (std::size_t s = 0; s < sheets.size(); ++s) {
        if (cancel.requested()) return cancelled;
        const auto& sh = sheets[s];
        Writer uri_w(env);
        uri_w << "xl/worksheets/sheet" << (s + 1) << ".xml";
        if (!uri_w.good()) return budget;
        if (auto r = out_entry.begin(uri_w.text()); !r) return std::unexpected(r.error());

        Writer& ws = out_entry.writer;
        ws << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
           << R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)";

        for (std::size_t r = 0; r < sh.row_numbers.size(); ++r) {
            if ((r & 0x3Fu) == 0 && cancel.requested()) return cancelled;
            const uint32_t row1 = sh.row_numbers[r];
            const uint32_t start = sh.row_offsets[r];
            const uint32_t end = sh.row_offsets[r + 1];

            ws << "<row r=\"" << row1 << "\">";
            for (uint32_t ci = start; ci < end; ++ci) {
                const uint32_t col1 = sh.cell_cols[ci];
                const Cell& cell = sh.cells[ci];
                uint32_t xf = 0;
                if (ci < sh.cell_style_ids.size() && sh.cell_style_ids[ci] != UINT32_MAX) {
                    xf = style_xf_ids[sh.cell_style_ids[ci]];
                }
                ws << "<c r=\"";
                write_ref_into(ws, row1 - 1, col1 - 1);
                ws << "\"";
                if (xf) ws << " s=\"" << xf << "\"";
                switch (cell.kind) {
                case 0:
                    ws << "/>";
                    break;
                case 1:
                    ws << "><v>" << cell.number << "</v></c>";
                    break;
                case 2:
                    if (use_shared) {
                        if (!counts.reference()) return std::unexpected(InternalError::SecurityLimit);
                        auto sid = intern_shared(cell.text);
                        if (!sid) return std::unexpected(sid.error());
                        ws << " t=\"s\"><v>" << *sid << "</v></c>";
                    } else {
                        ws << " t=\"inlineStr\"><is><t";
                        if (preserve_space(cell.text)) ws << " xml:space=\"preserve\"";
                        ws << ">";
                        ws.escape_cell(cell.text);
                        ws << "</t></is></c>";
                    }
                    break;
                case 3:
                    ws << " t=\"b\"><v>" << (cell.boolean ? 1 : 0) << "</v></c>";
                    break;
                case 4: {
                    Text f = cell.text;
                    if (f.starts_with('=')) f.remove_prefix(1);
                    ws << "><f>";
                    ws.escape_cell(f);
                    ws << "</f></c>";
                    break;
                }
                default:
                    ws << "/>";
                    break;
                }
            }
            ws << "</row>";
            ++total_rows;
            if (auto fr = out_entry.flush(false); !fr) return std::unexpected(fr.error());
        }
        ws << "</sheetData></worksheet>";
        if (auto r = out_entry.end(); !r) return std::unexpected(r.error());
    }

    // Stream sharedStrings.xml if requested.
    if (use_shared) {
        if (auto r = out_entry.begin("xl/sharedStrings.xml"); !r) return std::unexpected(r.error());
        Writer& sst = out_entry.writer;
        char header[192];
        sst << counts.header(static_cast<uint32_t>(shared_strings.size()), header);
        for (std::size_t i = 0; i < shared_strings.size(); ++i) {
            if ((i & 0xFFu) == 0 && cancel.requested()) return cancelled;
            sst << "<si><t";
            if (preserve_space(shared_strings[i])) sst << " xml:space=\"preserve\"";
            sst << ">";
            sst.escape_cell(shared_strings[i]);
            sst << "</t></si>";
            if (auto fr = out_entry.flush(false); !fr) return std::unexpected(fr.error());
        }
        sst << "</sst>";
        if (auto r = out_entry.end(); !r) return std::unexpected(r.error());
    }

    // Stream [Content_Types].xml.
    if (auto r = out_entry.begin("[Content_Types].xml"); !r) return std::unexpected(r.error());
    {
        Writer& ct = out_entry.writer;
        ct << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
           << R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
           << R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
           << R"(<Default Extension="xml" ContentType="application/xml"/>)"
           << R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
           << R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)";
        if (use_shared) {
            ct << R"(<Override PartName="/xl/sharedStrings.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml"/>)";
        }
        for (std::size_t s = 0; s < sheets.size(); ++s) {
            ct << R"(<Override PartName="/xl/worksheets/sheet)" << (s + 1)
               << R"(.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)";
        }
        ct << "</Types>";
    }
    if (auto r = out_entry.end(); !r) return std::unexpected(r.error());

    // Stream _rels/.rels.
    if (auto r = out_entry.begin("_rels/.rels"); !r) return std::unexpected(r.error());
    out_entry.writer
        << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        << R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        << R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
        << R"(</Relationships>)";
    if (auto r = out_entry.end(); !r) return std::unexpected(r.error());

    // Stream xl/workbook.xml.
    if (auto r = out_entry.begin("xl/workbook.xml"); !r) return std::unexpected(r.error());
    {
        Writer& wb = out_entry.writer;
        wb << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
           << R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets>)";
        for (std::size_t s = 0; s < sheets.size(); ++s) {
            wb << R"(<sheet name=")";
            wb.escape(sheets[s].name);
            wb << R"(" sheetId=")" << (s + 1) << R"(" r:id="rId)" << (s + 1) << R"("/>)";
        }
        wb << "</sheets></workbook>";
    }
    if (auto r = out_entry.end(); !r) return std::unexpected(r.error());

    // Stream xl/_rels/workbook.xml.rels.
    if (auto r = out_entry.begin("xl/_rels/workbook.xml.rels"); !r) return std::unexpected(r.error());
    {
        Writer& wbrels = out_entry.writer;
        wbrels << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
               << R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)";
        for (std::size_t s = 0; s < sheets.size(); ++s) {
            wbrels << R"(<Relationship Id="rId)" << (s + 1)
                   << R"(" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet)"
                   << (s + 1) << R"(.xml"/>)";
        }
        wbrels << R"(<Relationship Id="rIdStyles" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)";
        if (use_shared) {
            wbrels << R"(<Relationship Id="rIdSst" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings" Target="sharedStrings.xml"/>)";
        }
        wbrels << "</Relationships>";
    }
    if (auto r = out_entry.end(); !r) return std::unexpected(r.error());

    // Stream xl/styles.xml.
    if (auto r = zip.begin_entry("xl/styles.xml", cancel); !r) return std::unexpected(r.error());
    if (auto r = zip.write(Text(styles_xml.data(), styles_xml.size()), cancel); !r) return std::unexpected(r.error());
    if (auto r = zip.end_entry(cancel); !r) return std::unexpected(r.error());

    if (auto r = zip.seal(cancel); !r) return std::unexpected(r.error());
    return total_rows;
}

auto Document::stream_read_sheet(const SheetStreamReadOptions& opts,
                                 SheetStreamReadResult& out) const noexcept -> Expected<void> {
    if (cancel.requested()) return cancelled;
    if (opts.path.empty()) return invalid;

    const uint64_t max_archive = opts.max_archive_bytes ? opts.max_archive_bytes : kDefaultMaxArchiveBytes;
    opc::StreamZipReader zip;
    if (auto r = zip.open(env.memory, opts.path, max_archive, cancel); !r) return r;

    const Text locator = opts.has_sheet_locator && !opts.sheet_locator.empty() ? opts.sheet_locator : Text("sheet:0");

    // Resolve workbook URI via _rels/.rels (fallback xl/workbook.xml).
    String wb_uri(env.memory, Budget::staging);
    if (zip.has_entry("_rels/.rels")) {
        String root_rels_xml(env.memory, Budget::staging);
        if (auto r = zip.read_small_entry("_rels/.rels", 4u << 20, root_rels_xml, cancel); !r) return r;
        opc::XmlPull rpull;
        if (auto r = rpull.open(env.memory, Text(root_rels_xml.data(), root_rels_xml.size()), {.cancel = cancel}); !r)
            return r;
        for (;;) {
            auto e = rpull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind != Kind::Start || e->depth != 2 || e->ns() != kRelPkgNs || e->local() != "Relationship")
                continue;
            if (e->attr("TargetMode") == "External") continue;
            const Text type = e->attr("Type");
            if (type.ends_with("/officeDocument")) {
                if (!resolve_xl_target({}, e->attr("Target"), wb_uri)) return budget;
                break;
            }
        }
    }
    if (wb_uri.size() == 0) {
        if (!wb_uri.append("xl/workbook.xml", 15)) return budget;
    }

    const Text wb_uri_v(wb_uri.data(), wb_uri.size());
    String wb_xml(env.memory, Budget::staging);
    if (auto r = zip.read_small_entry(wb_uri_v, 8u << 20, wb_xml, cancel); !r) return r;

    // Parse workbook to resolve target sheet r:id using Worksheet::open locator semantics.
    String target_rid(env.memory, Budget::staging);
    {
        unsigned index = 0, target = UINT32_MAX;
        if (locator.starts_with("sheet:") && !number(locator.substr(6), target)) return stale;
        opc::XmlPull book;
        if (auto r = book.open(env.memory, Text(wb_xml.data(), wb_xml.size()), {.cancel = cancel}); !r) return r;
        bool in_sheets = false;
        for (;;) {
            auto e = book.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) return stale;
            if (e->kind == Kind::End && e->depth == 2 && is_ss_ns(e->ns()) && e->local() == "sheets") {
                in_sheets = false;
                continue;
            }
            if (e->kind != Kind::Start || !is_ss_ns(e->ns())) continue;
            if (e->depth == 2 && e->local() == "sheets") { in_sheets = true; continue; }
            if (!in_sheets || e->depth != 3 || e->local() != "sheet") continue;
            if (index++ != target && e->attr("name") != locator) continue;
            Text id = e->attr("http://schemas.openxmlformats.org/officeDocument/2006/relationships\x1f" "id");
            if (id.empty()) id = e->attr("http://purl.oclc.org/ooxml/officeDocument/relationships\x1f" "id");
            if (id.empty()) return malformed;
            if (!target_rid.append(id.data(), id.size())) return budget;
            break;
        }
    }

    // Build workbook rels URI and base dir.
    const std::size_t last_slash = wb_uri_v.rfind('/');
    const Text wb_dir = (last_slash == Text::npos) ? Text{} : wb_uri_v.substr(0, last_slash + 1u);
    const Text wb_leaf = (last_slash == Text::npos) ? wb_uri_v : wb_uri_v.substr(last_slash + 1u);
    String wb_rels_uri(env.memory, Budget::staging);
    if (!wb_rels_uri.append(wb_dir.data(), wb_dir.size()) ||
        !wb_rels_uri.append("_rels/", 6) ||
        !wb_rels_uri.append(wb_leaf.data(), wb_leaf.size()) ||
        !wb_rels_uri.append(".rels", 5)) {
        return budget;
    }

    String rels_xml(env.memory, Budget::staging);
    if (auto r = zip.read_small_entry(Text(wb_rels_uri.data(), wb_rels_uri.size()), 8u << 20, rels_xml, cancel); !r)
        return r;

    String sheet_uri(env.memory, Budget::staging);
    String sst_uri(env.memory, Budget::staging);
    {
        opc::XmlPull links;
        if (auto r = links.open(env.memory, Text(rels_xml.data(), rels_xml.size()), {.cancel = cancel}); !r) return r;
        const Text rid_v(target_rid.data(), target_rid.size());
        for (;;) {
            auto e = links.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind != Kind::Start || e->depth != 2 || e->ns() != kRelPkgNs || e->local() != "Relationship")
                continue;
            Text type = e->attr("Type");
            constexpr Text rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/";
            constexpr Text strict = "http://purl.oclc.org/ooxml/officeDocument/relationships/";
            if (type.starts_with(rel)) type.remove_prefix(rel.size());
            else if (type.starts_with(strict)) type.remove_prefix(strict.size());
            else continue;
            String* dest = nullptr;
            if (e->attr("Id") == rid_v && type == "worksheet") dest = &sheet_uri;
            else if (type == "sharedStrings") dest = &sst_uri;
            if (!dest) continue;
            const Text target = e->attr("Target");
            if (dest->size() > 0 || target.empty() || e->attr("TargetMode") == "External") return malformed;
            if (!resolve_xl_target(wb_dir, target, *dest)) return budget;
        }
    }
    if (sheet_uri.size() == 0) return stale;

    // Enforce upfront part size checks before inflating any worksheet or SST bytes.
    const uint64_t part_cap = opts.max_part_bytes ? opts.max_part_bytes : (2ULL << 30);
    if (opts.max_shared_string_bytes && sst_uri.size() > 0) {
        uint64_t sst_declared = 0;
        if (zip.entry_declared_bytes(Text(sst_uri.data(), sst_uri.size()), sst_declared) &&
            sst_declared > opts.max_shared_string_bytes) {
            return std::unexpected(InternalError::SecurityLimit);
        }
    }
    if (auto r = zip.open_entry(Text(sheet_uri.data(), sheet_uri.size()), part_cap, cancel); !r) return r;

    if (locator.size() > UINT32_MAX) return std::unexpected(InternalError::SecurityLimit);
    if (!out.text.append(locator.data(), locator.size())) return budget;
    out.sheet_name_length = static_cast<uint32_t>(locator.size());

    uint32_t row_cap = UINT32_MAX;
    if (opts.max_rows > 0) row_cap = (std::min)(row_cap, opts.max_rows);
    if (opts.limit > 0) row_cap = (std::min)(row_cap, opts.limit);

    struct ReadState {
        Environment& env;
        const SheetStreamReadOptions& opts;
        SheetStreamReadResult& out;
        Text sst_uri;
        Cancel cancel;
        uint32_t row_cap;
        opc::StreamXmlReader* reader{};

        SlabArena sst_arena;
        opc::StreamZipReader& archive;
        Vec<SharedText> sst;
        bool sst_loaded{};

        Vec<SheetStreamReadCell> row_cells;
        String val_buf;

        bool saw_root{};
        bool in_sd{};
        bool in_row{};
        bool skip_row{};
        bool in_cell{};
        bool in_v{};
        bool in_f{};
        bool in_is{};
        bool in_is_r{};
        bool in_is_t{};
        unsigned rph_depth{};
        bool row_ready{};
        bool stop_early{};
        uint64_t row_bytes{};

        unsigned next_row_1{};
        unsigned cur_r0{};
        unsigned next_col{};
        unsigned cur_col{};
        Cell cur_cell{};
        bool is_sst{};
        bool is_bool{};
        bool is_err{};
        bool is_lit{};
        bool is_formula{};

        ReadState(Environment& e, const SheetStreamReadOptions& o, SheetStreamReadResult& r,
                  Text s_uri, Cancel c, uint32_t rc, opc::StreamZipReader& zip) noexcept
            : env(e), opts(o), out(r), sst_uri(s_uri), cancel(c), row_cap(rc),
              sst_arena(e.memory, Budget::staging), archive(zip), sst(e.memory, Budget::staging),
              row_cells(e.memory, Budget::staging),
              val_buf(e.memory, Budget::staging) {}

        auto ensure_sst() noexcept -> Expected<void> {
            if (sst_loaded) return {};
            sst_loaded = true;
            return archive.with_related_cursor(this, [](void* context, opc::StreamZipReader& zip) noexcept {
                auto& s = *static_cast<ReadState*>(context);
                return load_stream_sst(s.env, zip, s.sst_uri, s.opts.max_shared_string_bytes,
                                       s.sst_arena, s.sst, s.cancel);
            });
        }

        auto finish_cell() noexcept -> Expected<void> {
            const Text raw = val_buf.size() ? Text(val_buf.data(), val_buf.size()) : Text{};
            SharedText* shared = nullptr;
            if (is_formula || is_lit || is_err) {
                cur_cell.text = raw;
                cur_cell.kind = is_formula ? 4 : is_err ? 5 : 2;
                if (cur_cell.kind == 5) {
                    for (unsigned ei = 1; ei <= 7; ++ei) if (errors[ei] == raw) cur_cell.error = ei;
                }
            } else if (is_sst) {
                unsigned idx{};
                if (auto r = ensure_sst(); !r) return r;
                if (!number(raw, idx) || idx >= sst.size()) return malformed;
                shared = &sst[idx];
                cur_cell.kind = 2;
                cur_cell.text = shared->length ? Text(shared->data, shared->length) : Text{};
            } else if (!raw.empty() && is_bool) {
                if (raw != "0" && raw != "1" && raw != "true" && raw != "false") return malformed;
                cur_cell.kind = 3;
                cur_cell.boolean = (raw == "1" || raw == "true");
            } else if (!raw.empty()) {
                cur_cell.kind = 1;
                auto [end, ec] = openxml::numeric::from_chars(raw.data(), raw.data() + raw.size(), cur_cell.number);
                if (ec != std::errc{} || end != raw.data() + raw.size() || !std::isfinite(cur_cell.number))
                    return malformed;
            }
            SheetStreamReadCell cell{cur_col + 1, cur_cell.kind};
            cell.number = cell.kind == 3 ? static_cast<double>(cur_cell.boolean) : cur_cell.number;
            if (!cur_cell.text.empty() && out.rows.size() < row_cap) {
                if (shared && shared->offset != UINT32_MAX) cell.text_offset = shared->offset;
                else {
                    if (cur_cell.text.size() > UINT32_MAX - out.text.size())
                        return std::unexpected(InternalError::SecurityLimit);
                    cell.text_offset = static_cast<uint32_t>(out.text.size());
                    if (!out.text.append(cur_cell.text.data(), cur_cell.text.size())) return budget;
                    if (shared) shared->offset = cell.text_offset;
                }
                cell.text_length = static_cast<uint32_t>(cur_cell.text.size());
            }
            return row_cells.push(cell);
        }

        auto finish_row() noexcept -> Expected<void> {
            if (skip_row || row_cells.size() == 0) return {};
            if (out.rows.size() >= row_cap) {
                out.truncated = true;
                stop_early = true;
                return {};
            }
            if (opts.max_row_bytes && row_bytes > opts.max_row_bytes) {
                return std::unexpected(InternalError::SecurityLimit);
            }
            if (row_cells.size() > UINT32_MAX - out.cells.size())
                return std::unexpected(InternalError::SecurityLimit);
            const uint32_t first_cell = static_cast<uint32_t>(out.cells.size());
            if (auto er = out.cells.append(row_cells.data(), row_cells.size()); !er) return er;
            return out.rows.push({cur_r0 + 1u, first_cell, static_cast<uint32_t>(row_cells.size())});
        }
    };

    ReadState st(env, opts, out, Text(sst_uri.data(), sst_uri.size()), cancel, row_cap, zip);

    opc::StreamXmlCallbacks cbs{};
    cbs.ctx = &st;
    cbs.on_start = [](void* raw, std::string_view ns, std::string_view local,
                      unsigned depth, const char* const* atts) noexcept {
        auto& s = *static_cast<ReadState*>(raw);
        if (s.in_row && !s.skip_row) {
            s.row_bytes += local.size() + 4u;
            for (std::size_t i = 0; atts && atts[i] && atts[i + 1]; i += 2) {
                s.row_bytes += std::strlen(atts[i]) + std::strlen(atts[i + 1]) + 4u;
            }
            if (s.opts.max_row_bytes && s.row_bytes > s.opts.max_row_bytes) {
                s.reader->abort(InternalError::SecurityLimit);
                return;
            }
        }
        if (s.rph_depth) return;
        if (depth == 0) {
            if (!is_ss_ns(ns) || local != "worksheet") {
                s.reader->abort(InternalError::InvalidXml);
                return;
            }
            s.saw_root = true;
            return;
        }
        if (!is_ss_ns(ns)) return;
        if (depth == 1 && local == "sheetData") { s.in_sd = true; return; }
        if (depth == 2 && s.in_sd && local == "row") {
            unsigned r1 = s.next_row_1 + 1u;
            Text rattr;
            if (find_expat_attr(atts, {}, "r", rattr) && !rattr.empty() && !number(rattr, r1)) {
                s.reader->abort(InternalError::InvalidXml);
                return;
            }
            if (r1 <= s.next_row_1 || r1 > max_rows) {
                s.reader->abort(InternalError::InvalidXml);
                return;
            }
            s.next_row_1 = r1;
            s.cur_r0 = r1 - 1u;
            s.in_row = true;
            s.skip_row = (s.cur_r0 < s.opts.start_row0);
            s.row_bytes = 12u;
            s.row_cells.clear();
            s.next_col = 0;
            return;
        }
        if (!s.in_row || s.skip_row) return;
        if (depth == 3 && local == "c") {
            unsigned rr = s.cur_r0, col = s.next_col;
            Text cref;
            if (find_expat_attr(atts, {}, "r", cref) && !cref.empty() && !address(cref, rr, col)) {
                s.reader->abort(InternalError::InvalidXml);
                return;
            }
            if (rr != s.cur_r0 || col < s.next_col || col >= max_cols) {
                s.reader->abort(InternalError::InvalidXml);
                return;
            }
            s.cur_col = col;
            s.next_col = col + 1u;
            s.cur_cell = Cell{};
            Text sattr;
            if (find_expat_attr(atts, {}, "s", sattr) && !sattr.empty()) {
                if (!number(sattr, s.cur_cell.style)) {
                    s.reader->abort(InternalError::InvalidXml);
                    return;
                }
                s.cur_cell.apply_style = true;
            }
            Text type;
            find_expat_attr(atts, {}, "t", type);
            s.is_sst = (type == "s");
            s.is_bool = (type == "b");
            s.is_err = (type == "e");
            s.is_lit = (type == "inlineStr" || type == "str" || type == "d");
            s.is_formula = false;
            s.in_cell = true;
            s.in_v = s.in_f = s.in_is = s.in_is_r = s.in_is_t = false;
            s.val_buf.clear();
            return;
        }
        if (!s.in_cell) return;
        if (depth == 4) {
            if (local == "f") {
                Text ft;
                find_expat_attr(atts, {}, "t", ft);
                if (ft == "shared" || ft == "array") {
                    s.reader->abort(InternalError::Conflict);
                    return;
                }
                s.is_formula = s.in_f = true;
                if (!s.val_buf.push('=')) s.reader->abort(InternalError::BudgetExceeded);
            } else if (!s.is_formula && local == "v") {
                s.in_v = true;
            } else if (!s.is_formula && local == "is") {
                s.in_is = true;
            }
        } else if (s.in_is && depth == 5) {
            if (local == "t") s.in_is_t = true;
            else if (local == "r") s.in_is_r = true;
            else if (local == "rPh") s.rph_depth = depth + 1u;
        } else if (s.in_is_r && depth == 6 && local == "t") {
            s.in_is_t = true;
        }
    };
    cbs.on_end = [](void* raw, std::string_view ns, std::string_view local, unsigned depth) noexcept {
        auto& s = *static_cast<ReadState*>(raw);
        if (s.rph_depth) { if (depth + 1u == s.rph_depth) s.rph_depth = 0; return; }
        if (!is_ss_ns(ns)) return;
        if (depth == 6 && s.in_is_r && local == "t") s.in_is_t = false;
        else if (depth == 5 && s.in_is) {
            if (local == "t") s.in_is_t = false;
            else if (local == "r") s.in_is_r = false;
        } else if (depth == 4 && s.in_cell) {
            if (local == "f") s.in_f = false;
            else if (local == "v") s.in_v = false;
            else if (local == "is") s.in_is = false;
        } else if (depth == 3 && s.in_cell && local == "c") {
            if (auto r = s.finish_cell(); !r) { s.reader->abort(r.error()); return; }
            s.in_cell = false;
        } else if (depth == 2 && s.in_row && local == "row") {
            if (auto r = s.finish_row(); !r) { s.reader->abort(r.error()); return; }
            s.in_row = false;
            if (s.stop_early) {
                s.row_ready = true;
                s.reader->suspend();
            }
        } else if (depth == 1 && s.in_sd && local == "sheetData") {
            s.in_sd = false;
        }
    };
    cbs.on_text = [](void* raw, std::string_view utf8, unsigned) noexcept {
        auto& s = *static_cast<ReadState*>(raw);
        if (s.rph_depth || !s.in_row || s.skip_row) return;
        s.row_bytes += utf8.size();
        if (s.opts.max_row_bytes && s.row_bytes > s.opts.max_row_bytes) {
            s.reader->abort(InternalError::SecurityLimit);
            return;
        }
        if (s.in_f || s.in_v || s.in_is_t) {
            if (!s.val_buf.append(utf8.data(), utf8.size())) {
                s.reader->abort(InternalError::BudgetExceeded);
            }
        }
    };

    opc::StreamXmlReader xml;
    st.reader = &xml;
    const uint64_t parser_cap = opts.max_row_bytes ? std::max<uint64_t>(opts.max_row_bytes + (16ULL << 20), 32ULL << 20)
                                                   : (64ULL << 20);
    if (auto r = xml.open(env.memory, cbs, parser_cap, 128u); !r) {
        zip.close_entry();
        return r;
    }

    Vec<char> io_buf(env.memory, Budget::staging);
    if (!io_buf.append_uninitialized(kStreamChunkBytes)) {
        zip.close_entry();
        return budget;
    }
    bool zip_eof = false;
    bool final_sent = false;
    for (;;) {
        if (cancel.requested()) { zip.close_entry(); return cancelled; }
        if (st.stop_early) break;
        if (xml.suspended()) {
            auto r = xml.resume(cancel);
            if (!r) { zip.close_entry(); return std::unexpected(r.error()); }
            continue;
        }
        if (!zip_eof) {
            std::size_t got = 0;
            auto more = zip.read_chunk(io_buf.data(), io_buf.size(), got, cancel);
            if (!more) { zip.close_entry(); return std::unexpected(more.error()); }
            if (got > 0) {
                auto pr = xml.parse_chunk(std::string_view(io_buf.data(), got), false, cancel);
                if (!pr) { zip.close_entry(); return std::unexpected(pr.error()); }
                if (!*more) zip_eof = true;
                continue;
            }
            zip_eof = true;
        }
        if (!final_sent) {
            final_sent = true;
            auto pr = xml.parse_chunk({}, true, cancel);
            if (!pr) { zip.close_entry(); return std::unexpected(pr.error()); }
            continue;
        }
        break;
    }
    zip.close_entry();
    return {};
}

} // namespace ox
