#include "Worksheet.hpp"
#include "../XmlWriter.hpp"
#include "../tx/SheetPools.hpp"
#include <algorithm>
#include <cmath>

namespace ox {
using namespace sheet;

auto valid_cell(const Cell& cell) noexcept -> bool {
    if (cell.kind > 5 || (cell.apply_style && cell.style >= 65490)) return false;
    if (cell.kind == 1) return std::isfinite(cell.number);
    if (cell.kind == 3) return cell.boolean <= 1;
    if (cell.kind == 5) return cell.error && cell.error <= 7;
    if (cell.kind != 2 && cell.kind != 4) return true;
    Text value = cell.text;
    if (cell.kind == 4 && value.starts_with('=')) value.remove_prefix(1);
    unsigned depth = 0;
    char quote = 0;
    for (unsigned char c : value) {
        if (c < 32 && c != '\n' && c != '\r' && c != '\t') return false;
        if (cell.kind != 4) continue;
        if (quote) {
            if (c == quote) quote = 0;
        } else if (c == '"' || c == '\'') quote = c;
        else if (c == '(') ++depth;
        else if (c == ')') {
            if (!depth) return false;
            --depth;
        }
    }
    return cell.kind == 2 || (!quote && !depth && value.find_first_not_of(" \r\n\t") != Text::npos);
}

auto Document::sheet_snapshot(String& buffer) const noexcept -> Expected<Text> {
    if (sheet_.text().empty()) return Text(R"(<sheetData xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"/>)");
    if (!pools_) return sheet_.text();
    uint64_t bytes{};
    if (auto r = snapshot(nullptr, 0, bytes); !r) return std::unexpected(r.error());
    if (bytes > SIZE_MAX) return budget;
    auto data = buffer.append_uninitialized(static_cast<std::size_t>(bytes));
    if (!data) return std::unexpected(data.error());
    if (auto r = snapshot(*data, buffer.size(), bytes); !r) return std::unexpected(r.error());
    return Text(*data, buffer.size()).substr(grid_.text().size() + math_.text().size());
}

auto Document::install_sheet(HybridTxEngine* writer, Text uri, Text xml, const Blob* original_plain) noexcept -> Expected<void> {
    if (packaged()) return install_xml(writer, uri, xml, cancel, XmlChange::General, 1, original_plain);
    if (auto r = replace(sheet_, xml); !r) return r;
    if (pools_) std::exchange(pools_, nullptr)->release();
    return {};
}

namespace {
void reference(Writer& out, unsigned row, unsigned col, bool fixed_row = false, bool fixed_col = false) noexcept {
    char letters[3];
    unsigned n = 3;
    for (++col; col; col /= 26) {
        --col;
        letters[--n] = static_cast<char>('A' + col % 26);
    }
    if (fixed_col) out << "$";
    out << Text(letters + n, 3 - n);
    if (fixed_row) out << "$";
    out << row + 1;
}

void emit_cell(Writer& out, Text p, unsigned row, unsigned col, Cell cell,
               uint32_t shared_id = UINT32_MAX) noexcept {
    out << "<" << p << "c r=\"";
    reference(out, row, col);
    out << "\"";
    if (cell.apply_style) out << " s=\"" << cell.style << "\"";
    switch (cell.kind) {
    case 0: out << "/>"; return;
    case 1: out << "><" << p << "v>" << cell.number << "</" << p << "v>"; break;
    case 2:
        if (shared_id != UINT32_MAX) {
            out << " t=\"s\"><" << p << "v>" << shared_id << "</" << p << "v>";
            break;
        }
        out << " t=\"inlineStr\"><" << p << "is><" << p << "t";
        if (preserve_space(cell.text)) out << " xml:space=\"preserve\"";
        out << ">";
        out.escape_cell(cell.text);
        out << "</" << p << "t></" << p << "is>";
        break;
    case 3: out << " t=\"b\"><" << p << "v>" << cell.boolean << "</" << p << "v>"; break;
    case 4:
        if (cell.text.starts_with('=')) cell.text.remove_prefix(1);
        out << "><" << p << "f>";
        out.escape_cell(cell.text);
        out << "</" << p << "f>";
        break;
    case 5:
        out << " t=\"e\"><" << p << "v>";
        out.escape(cell.error ? errors[cell.error] : cell.text);
        out << "</" << p << "v>";
        break;
    }
    out << "</" << p << "c>";
}

// Locate the raw span of one unqualified attribute on a validated start
// tag. Preserve all other attributes, prefixes, and extension payloads.
Text attribute(Text xml, Text name) noexcept {
    std::size_t pos = xml.find_first_of(" \t\r\n/>");
    while (pos < xml.size()) {
        auto key = xml.find_first_not_of(" \t\r\n", pos);
        if (key == Text::npos || xml[key] == '/' || xml[key] == '>') break;
        auto split = xml.find_first_of("= \t\r\n", key);
        auto quote = xml.find_first_of("\"'", split);
        if (quote == Text::npos) break;
        auto end = xml.find(xml[quote], quote + 1);
        if (end == Text::npos) break;
        if (xml.substr(key, split - key) == name) return xml.substr(pos, end + 1 - pos);
        pos = end + 1;
    }
    return {};
}

// Rectangles are clipped to the write window. Row events maintain the
// difference array of blocked columns, including overlapping merge records.
// Advance even for blank cells: the next nonblank may be inside an interval.
class MergeSweep {
    struct Event {
        unsigned row, begin, end;
        int delta;
    };
    Vec<Event> events;
    Vec<int64_t> columns;
    std::size_t next{};
    int64_t active{};
public:
    explicit MergeSweep(Environment& env) noexcept
        : events(env.memory, Budget::staging), columns(env.memory, Budget::staging) {}

    auto prepare(const Worksheet& source, CellRange window) noexcept -> Expected<void> {
        Vec<CellRange> merges(source.doc.env.memory, Budget::staging);
        if (auto r = source.load_merges(merges, window); !r) return r;
        if (!merges.size()) return {};
        const auto bottom = window.row + window.rows;
        auto block = [&](unsigned top, unsigned stop, unsigned left, unsigned right) noexcept {
            if (left == right || top == stop) return true;
            left -= window.col;
            right -= window.col;
            return events.push({top, left, right, 1}) &&
                   (stop == bottom || events.push({stop, left, right, -1}));
        };
        for (std::size_t i = 0; i < merges.size(); ++i) {
            if (source.doc.cancel.requested()) return cancelled;
            const auto& m = merges[i];
            auto top = std::max(window.row, m.row);
            const auto stop = std::min(bottom, m.row + m.rows);
            const auto left = std::max(window.col, m.col);
            const auto right = std::min(window.col + window.cols, m.col + m.cols);
            if (top == m.row && left == m.col) {
                if (!block(top, top + 1, left + 1, right)) return budget;
                ++top;
            }
            if (!block(top, stop, left, right)) return budget;
        }
        if (!events.size()) return {};
        auto data = columns.append_uninitialized(window.cols + 1);
        if (!data) return budget;
        std::fill_n(*data, columns.size(), 0);
        return sort_index(events, [](const Event& a, const Event& b) noexcept {
            return a.row < b.row;
        }, source.doc.cancel);
    }

    auto advance(unsigned row, unsigned offset, Cancel cancel) noexcept -> Expected<bool> {
        if (!columns.size()) return false;
        if (!offset) {
            active = 0;
            while (next < events.size() && events[next].row == row) {
                if (cancel.requested()) return cancelled;
                const auto& e = events[next++];
                columns[e.begin] += e.delta;
                columns[e.end] -= e.delta;
            }
        }
        active += columns[offset];
        return active != 0;
    }
};

// Copy untouched source spans verbatim. Insertions occur before the first
// following row/cell, so gaps and self-closing containers require no padding.
struct Patch {
    const Worksheet& source;
    Writer out;
    Blob numeric_blob{};
    std::size_t cursor{};
    bool numeric_only{};
    Vec<CellRange> edits;
    explicit Patch(const Worksheet& s) noexcept : source(s), out(s.doc.env),
        edits(s.doc.env.memory, Budget::staging) {}

    // Coalesce only cells actually overwritten, in row-major order. Blanks
    // skipped by matrix writes and the unwritten suffix are not dirty.
    auto record(unsigned row, unsigned col) noexcept -> Expected<void> {
        if (edits.size()) {
            auto& last = edits[edits.size() - 1];
            if (last.row == row && last.col + last.cols == col) {
                ++last.cols;
                return {};
            }
            if (edits.size() > 1) {
                auto& prev = edits[edits.size() - 2];
                if (prev.row + prev.rows == last.row && prev.col == last.col && prev.cols == last.cols) {
                    prev.rows += last.rows;
                    edits.truncate(edits.size() - 1);
                }
            }
        }
        return edits.push({row, col, 1, 1});
    }

    auto invalidate(Document& doc, HybridTxEngine* writer, Writer& stripped) const noexcept -> Expected<Text> {
        const auto xml = numeric_only ? numeric_blob.text() : out.text();
        if (auto r = invalidate_workbook_formula_caches(doc, writer, source.uri, source.name,
                {edits.data(), edits.size()}, doc.cancel, xml, &stripped); !r) return std::unexpected(r.error());
        return stripped.size() ? stripped.text() : xml;
    }
    void until(std::size_t pos) noexcept {
        out << source.xml.substr(cursor, pos - cursor);
        cursor = pos;
    }
    void consume(Text span) noexcept {
        until(source.offset(span));
        cursor += span.size();
    }
    void expand(Text tag) noexcept {
        consume(tag);
        out << tag.substr(0, tag.size() - 2) << ">";
    }
    bool restyle(Text raw, unsigned style) noexcept {
        auto attr = attribute(raw, "s");
        if (!attr.empty()) consume(attr);
        else {
            if (!style) return true;
            auto pos = raw.find_first_of(" \t\r\n/>");
            if (pos == Text::npos) return false;
            until(source.offset(raw) + pos);
        }
        if (style) out << " s=\"" << style << "\"";
        return true;
    }
    void extend(CellRange b) noexcept {
        auto old = source.extent;
        if (!old.rows) return;
        auto r0 = std::min(b.row, old.row), c0 = std::min(b.col, old.col);
        auto r1 = std::max(b.row + b.rows, old.row + old.rows);
        auto c1 = std::max(b.col + b.cols, old.col + old.cols);
        if (r0 == old.row && c0 == old.col && r1 == old.row + old.rows && c1 == old.col + old.cols) return;
        auto ref = attribute(source.dimension, "ref");
        if (ref.empty()) return;
        consume(ref);
        out << " ref=\"";
        reference(out, r0, c0);
        out << ":";
        reference(out, r1 - 1, c1 - 1);
        out << "\"";
    }
    auto merge(const Matrix& m, unsigned count, bool preserve, const CopyOptions* copy = nullptr) noexcept -> Expected<void> {
        const Text p = source.prefix;
        const unsigned height = (count - 1) / m.cols + 1;
        const CellRange extent{m.row, m.col, height, std::min(count, m.cols)};
        const unsigned full = count / m.cols;
        CellRange prefix[2];
        std::size_t parts = 0;
        if (full) prefix[parts++] = {m.row, m.col, full, m.cols};
        if (count % m.cols) prefix[parts++] = {m.row + full, m.col, 1, count % m.cols};
        if (auto r = source.check_formula_groups({prefix, parts}); !r) return r;
        extend(extent);
        if (!cursor && !copy && preserve && count == 1 && !source.numeric_value.empty()) {
            const auto cell = m.get(m.source, 0);
            if (cell.kind == 1 && !cell.apply_style && std::isfinite(cell.number)) {
                // No dimension, attribute or markup changes. Assemble the patched
                // XML directly into a single immutable Blob to avoid double-copying
                // multi-tens-of-MB worksheets.
                const std::size_t off = source.offset(source.numeric_value);
                const std::size_t end_off = off + source.numeric_value.size();
                Writer num_w(source.doc.env);
                num_w << cell.number;
                if (!num_w.good()) return budget;
                const Text num_txt = num_w.text();
                const std::size_t total_sz = off + num_txt.size() + (source.xml.size() - end_off);
                auto assembled = source.doc.env.blobs.assemble_unindexed(
                    total_sz, [&](std::byte* dst) noexcept -> Expected<void> {
                        std::memcpy(dst, source.xml.data(), off);
                        std::memcpy(dst + off, num_txt.data(), num_txt.size());
                        std::memcpy(dst + off + num_txt.size(), source.xml.data() + end_off,
                                    source.xml.size() - end_off);
                        return {};
                    }, Budget::private_chunks);
                if (!assembled) return std::unexpected(assembled.error());
                numeric_blob = std::move(*assembled);
                numeric_only = true;
                return record(m.row, m.col);
            }
        }
        const bool empty = source.data.ends_with("/>");
        if (empty) expand(source.data);
        std::size_t next = 0;
        for (unsigned i = 0; i < count;) {
            const unsigned row = m.row + i / m.cols;
            auto* current = next < source.rows.size() ? &source.rows[next] : nullptr;
            const bool present = current && current->index == row;
            const bool close = !present || current->start.ends_with("/>");
            if (present) {
                ++next;
                if (close) expand(current->start);
            } else {
                until(current ? source.offset(current->start) : source.insert);
                out << "<" << p << "row r=\"" << row + 1 << "\">";
            }
            std::size_t slot = 0;
            for (unsigned j = 0; j < m.cols && i < count; ++j, ++i) {
                if (source.doc.cancel.requested()) return cancelled;
                const auto col = m.col + j;
                auto* old = present && slot < current->count ? &source.slots[current->first + slot] : nullptr;
                const bool exists = old && old->col == col;
                if (exists) ++slot;
                Cell cell = m.get(m.source, i);
                if (!copy && !cell.kind && !cell.apply_style) continue;
                if (copy && !copy->values && cell.kind != 4) {
                    if (!copy->formats) continue;
                    if (exists) {
                        if (!restyle(old->xml, cell.style)) return malformed;
                        continue;
                    }
                    if (!cell.apply_style) continue;
                    cell.kind = 0;
                }
                if (cell.kind || exists) {
                    if (auto r = record(row, col); !r) return r;
                }
                if (exists) {
                    consume(old->xml);
                    if (preserve && !cell.apply_style && old->style) {
                        cell.style = old->style;
                        cell.apply_style = true;
                    }
                } else if (present) until(old ? source.offset(old->xml) : current->insert);
                if (cell.kind || cell.apply_style) emit_cell(out, p, row, col, cell);
                if (!out.good()) return budget;
            }
            if (close) out << "</" << p << "row>";
        }
        if (empty) out << "</" << p << "sheetData>";
        until(source.xml.size());
        if (!out.good()) return budget;
        return {};
    }
};
} // namespace

// Merge all replacements into the original XML in row/column order. Old slots
// and new cells advance together, so style lookup never rescans a row.
auto sheet::replace_grids(Worksheet& source, std::span<const GridReplacement> grids,
                          Vec<CellRange>& edited, Writer& out, uint64_t& removed_shared) noexcept -> Expected<void> {
    auto& env = source.doc.env;
    if (grids.empty()) return invalid;
    unsigned top = max_rows, left = max_cols, bottom = 0, right = 0;
    for (const auto& grid : grids) {
        const auto& a = grid.previous;
        const auto& b = grid.current;
        if (!fits(a) || !fits(b) || a.row != b.row || a.col != b.col ||
            uint64_t(b.rows) * b.cols != grid.cells.size() ||
            (!grid.shared_ids.empty() && grid.shared_ids.size() != grid.cells.size())) return invalid;
        top = std::min(top, b.row);
        left = std::min(left, b.col);
        bottom = std::max(bottom, b.row + std::max(a.rows, b.rows));
        right = std::max(right, b.col + std::max(a.cols, b.cols));
        if (!edited.push(b)) return budget;
        if ((a.rows > b.rows || a.cols > b.cols) && !edited.push(a)) return budget;
    }
    if (auto r = source.check_formula_groups({edited.data(), edited.size()}); !r) return r;
    Vec<CellRange> merges(env.memory, Budget::staging);
    if (auto r = source.load_merges(merges); !r) return r;
    CellRange bounds{top, left, bottom - top, right - left};
    Vec<SlotAttributes> attributes(env.memory, Budget::staging);
    if (auto r = source.scan(bounds, nullptr, &attributes); !r) return r;

    struct Segment {
        unsigned row, col, end;
        const GridReplacement* grid;
    };
    Vec<Segment> segments(env.memory, Budget::staging);
    for (const auto& grid : grids) {
        const auto& a = grid.previous;
        const auto& b = grid.current;
        // Inspect only the intersection with each merge. Unrelated merges
        // must not turn every output cell into a scan of the entire list.
        for (std::size_t i = 0; i < merges.size(); ++i) {
            const auto& m = merges[i];
            const unsigned c0 = std::max(m.col, b.col), c1 = std::min(m.col + m.cols, b.col + b.cols);
            if (c0 >= c1) continue;
            const unsigned r1 = std::min(m.row + m.rows, b.row + b.rows);
            for (unsigned r = std::max(m.row, b.row); r < r1; ++r) {
                if (source.doc.cancel.requested()) return cancelled;
                for (unsigned c = c0; c < c1; ++c) {
                    if ((r != m.row || c != m.col) && grid.cells[std::size_t(r - b.row) * b.cols + c - b.col].kind)
                        return std::unexpected(InternalError::Conflict);
                }
            }
        }
        for (unsigned i = 0; i < b.rows; ++i) {
            const unsigned width = i < a.rows ? std::max(a.cols, b.cols) : b.cols;
            if (!segments.push({b.row + i, b.col, b.col + width, &grid})) return budget;
        }
        // A stale tail can span a million empty rows. Only visit actual rows.
        if (a.rows > b.rows && source.rows.size()) {
            const auto end = source.rows.data() + source.rows.size();
            auto row = std::lower_bound(source.rows.data(), end, b.row + b.rows,
                [](const Row& r, unsigned index) { return r.index < index; });
            for (; row != end && row->index < a.row + a.rows; ++row) {
                if (!segments.push({row->index, a.col, a.col + a.cols, &grid})) return budget;
            }
        }
    }
    auto before = [](const Segment& a, const Segment& b) {
        return a.row < b.row || (a.row == b.row && a.col < b.col);
    };
    if (grids.size() > 1) {
        if (auto r = sort_index(segments, before, source.doc.cancel); !r) return r;
    }

    Patch patch(source);
    patch.out.reserve(source.xml.size());
    patch.extend(bounds);
    const Text p = source.prefix;
    const bool empty = source.data.ends_with("/>");
    if (empty) patch.expand(source.data);
    std::size_t ri = 0;
    for (std::size_t i = 0; i < segments.size();) {
        if (source.doc.cancel.requested()) return cancelled;
        const auto row = segments[i].row;
        while (ri < source.rows.size() && source.rows[ri].index < row) ++ri;
        const Row* next = ri < source.rows.size() ? &source.rows[ri] : nullptr;
        const Row* existing = next && next->index == row ? next : nullptr;
        const bool close = !existing || existing->start.ends_with("/>");
        if (existing) {
            if (close) patch.expand(existing->start);
        } else {
            if (!empty) patch.until(next ? source.offset(next->start) : source.insert);
            patch.out << "<" << p << "row r=\"" << row + 1 << "\">";
        }
        std::size_t si = 0;
        auto slot = [&]() -> const Slot* {
            return existing && si < existing->count ? &source.slots[existing->first + si] : nullptr;
        };
        auto replace = [&](const Slot& old, Cell& cell) {
            patch.consume(old.xml);
            cell.style = old.style;
            const auto flags = attributes[existing->first + si];
            cell.apply_style = flags.styled;
            if (flags.shared) ++removed_shared;
            ++si;
        };
        unsigned previous_end = 0;
        for (; i < segments.size() && segments[i].row == row; ++i) {
            const auto& seg = segments[i];
            if (seg.col < previous_end) return std::unexpected(InternalError::Conflict);
            previous_end = seg.end;
            while (slot() && slot()->col < seg.col) ++si;
            const auto& grid = *seg.grid;
            const auto& b = grid.current;
            const auto dr = row - b.row;
            if (dr < b.rows) {
                for (unsigned j = 0; j < b.cols; ++j) {
                    const auto idx = std::size_t(dr) * b.cols + j;
                    Cell cell = grid.cells[idx];
                    const auto col = b.col + j;
                    if (cell.kind == 1 && !std::isfinite(cell.number)) return invalid;
                    const auto* old = slot();
                    if (old && old->col == col) replace(*old, cell);
                    else if (cell.kind && !close) patch.until(old ? source.offset(old->xml) : existing->insert);
                    if (cell.kind || cell.apply_style)
                        emit_cell(patch.out, p, row, col, cell, grid.shared_ids.empty() ? UINT32_MAX : grid.shared_ids[idx]);
                }
            }
            while (slot() && slot()->col < seg.end) {
                const auto* old = slot();
                Cell blank{};
                replace(*old, blank);
                if (blank.apply_style) emit_cell(patch.out, p, row, old->col, blank);
            }
        }
        if (close) patch.out << "</" << p << "row>";
        if (!patch.out.good()) return budget;
    }
    if (empty) patch.out << "</" << p << "sheetData>";
    patch.until(source.xml.size());
    if (!patch.out.good()) return budget;
    out = std::move(patch.out);
    return {};
}

auto Document::write_matrix(HybridTxEngine* writer, Text locator, Matrix m, Receipt& receipt,
                            bool preserve, bool append) noexcept -> Expected<void> {
    if (!fits({m.row, m.col, m.rows, m.cols}) || uint64_t(m.rows) * m.cols > UINT32_MAX || m.mode > 2) return invalid;
    if (!packaged() && sheet_.text().empty() && m.mode != 1 && locator == "sheet:0") return matrix(m, receipt);
    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return r;
    if (append) {
        if (auto r = source.scan({max_rows, 0, 0, 0}); !r) return r;
        m.row = source.next_row;
        if (m.row > max_rows - m.rows) return invalid;
    }
    unsigned count = 0, styles = 0;
    InternalError fail_err = InternalError::InvalidArgument;
    {
        MergeSweep merges(env);
        if (auto r = merges.prepare(source, {m.row, m.col, m.rows, m.cols}); !r) return r;
        for (; count < m.rows * m.cols; ++count) {
            if (cancel.requested()) return cancelled;
            auto cell = m.get(m.source, count);
            if (cell.apply_style && !styles) {
                auto available = source.formats();
                if (!available) return std::unexpected(available.error());
                styles = *available;
            }
            auto blocked = merges.advance(m.row + count / m.cols, count % m.cols, cancel);
            if (!blocked) return std::unexpected(blocked.error());
            const bool bad_merge = cell.kind != 0 && *blocked;
            if (bad_merge || !valid_cell(cell) || (cell.apply_style && cell.style >= styles)) {
                receipt.failed = count;
                fail_err = bad_merge ? InternalError::Conflict : InternalError::InvalidArgument;
                if (m.mode != 1 || !count) return std::unexpected(fail_err);
                break;
            }
        }
    }
    if (!append) {
        if (auto r = source.scan({m.row, m.col, (count - 1) / m.cols + 1, m.cols}); !r) return r;
    }
    Patch patch(source);
    if (auto r = patch.merge(m, count, preserve); !r) return r;
    if (m.mode != 2) {
        Writer stripped(env);
        auto xml = patch.invalidate(*this, writer, stripped);
        if (!xml) return std::unexpected(xml.error());
        if (patch.numeric_only && !stripped.size()) {
            if (auto r = install_xml_blob(writer, source.uri, std::move(patch.numeric_blob),
                                          cancel, XmlChange::NumericText, 1, &source.part); !r) return r;
        } else if (auto r = install_sheet(writer, source.uri, *xml, &source.part); !r) return r;
    }
    receipt.processed = count;
    if (receipt.failed != UINT64_MAX) return std::unexpected(fail_err);
    return {};
}

auto Document::read_range(Text locator, Text range, RangeData& result, bool cached) const noexcept -> Expected<void> {
    auto& b = result.bounds;
    if (!parse_range(range, b)) return invalid;
    auto count = uint64_t(b.rows) * b.cols;
    if (count > 1048576) return std::unexpected(InternalError::SecurityLimit);
    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return r;
    auto data = result.cells.append_uninitialized(static_cast<std::size_t>(count));
    if (!data) return std::unexpected(data.error());
    std::fill_n(*data, static_cast<std::size_t>(count), Cell{});
    source.cached_values = cached;
    return source.scan(b, &result);
}

auto Document::clear_range(HybridTxEngine* writer, Text locator, Text range, Text scope) noexcept -> Expected<uint32_t> {
    CellRange b;
    if (!parse_range(range, b) || (scope != "contents" && scope != "all" && scope != "formats")) return invalid;
    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());
    if (auto r = source.scan(b); !r) return std::unexpected(r.error());
    if (scope != "formats") {
        if (auto r = source.check_formula_groups(b); !r) return std::unexpected(r.error());
    }
    Patch patch(source);
    uint32_t changed = 0;
    for (std::size_t i = 0; i < source.rows.size(); ++i) {
        const auto& row = source.rows[i];
        for (std::size_t j = 0; j < row.count; ++j) {
            if (cancel.requested()) return cancelled;
            auto slot = source.slots[row.first + j];
            if (scope == "formats") {
                if (!slot.style) continue;
                if (!patch.restyle(slot.xml, 0)) return malformed;
            } else {
                if (auto r = patch.record(row.index, slot.col); !r) return std::unexpected(r.error());
                patch.consume(slot.xml);
                if (scope == "contents" && slot.style) {
                    Cell blank{};
                    blank.style = slot.style;
                    blank.apply_style = true;
                    emit_cell(patch.out, source.prefix, row.index, slot.col, blank);
                }
            }
            ++changed;
        }
    }
    if (!changed) return 0;
    patch.until(source.xml.size());
    if (!patch.out.good()) return budget;
    Writer stripped(env);
    auto xml = patch.invalidate(*this, writer, stripped);
    if (!xml) return std::unexpected(xml.error());
    if (auto r = install_sheet(writer, source.uri, *xml, &source.part); !r) return std::unexpected(r.error());
    return changed;
}

namespace {
bool letter(char c) noexcept { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool digit(char c) noexcept { return c >= '0' && c <= '9'; }
bool name_char(char c) noexcept {
    return letter(c) || digit(c) || c == '_' || c == '.' || static_cast<unsigned char>(c) >= 128;
}

// Only shift standalone A1 references. Quoted text, sheet names, structured
// references and function names (including LOG10) must remain byte-identical.
auto translate(Environment& env, SlabArena& arena, Text f, int dr, int dc) noexcept -> Expected<Text> {
    Writer out(env);
    std::size_t start = 0;
    for (std::size_t i = 0; i < f.size();) {
        if (f[i] == '"' || f[i] == '\'' || f[i] == '[') {
            char close = f[i] == '[' ? ']' : f[i];
            i = f.find(close, i + 1);
            if (i == Text::npos) return invalid;
            ++i;
            continue;
        }
        if ((i && name_char(f[i-1])) || (f[i] != '$' && !letter(f[i]))) { ++i; continue; }
        std::size_t j = i;
        const bool fixed_col = f[j] == '$';
        if (fixed_col) ++j;
        char ref[10];
        unsigned n = 0;
        while (j < f.size() && letter(f[j]) && n < 3) ref[n++] = f[j++];
        const bool fixed_row = j < f.size() && f[j] == '$';
        if (fixed_row) ++j;
        while (j < f.size() && digit(f[j]) && n < sizeof(ref)) ref[n++] = f[j++];
        unsigned row{}, col{};
        if (!address({ref, n}, row, col) ||
            (j < f.size() && (name_char(f[j]) || f[j] == '(' || f[j] == '!'))) { ++i; continue; }
        int r = static_cast<int>(row) + (fixed_row ? 0 : dr);
        int c = static_cast<int>(col) + (fixed_col ? 0 : dc);
        out << f.substr(start, i - start);
        if (r < 0 || c < 0 || unsigned(r) >= max_rows || unsigned(c) >= max_cols) out << "#REF!";
        else reference(out, r, c, fixed_row, fixed_col);
        i = start = j;
    }
    if (!start) return f;
    out << f.substr(start);
    if (!out.good()) return budget;
    return keep(arena, out.text());
}
} // namespace

auto Document::copy_range(HybridTxEngine* writer, Text locator, Text from, Text to,
                          CopyOptions options) noexcept -> Expected<uint32_t> {
    CellRange b;
    if (!parse_range(from, b)) return invalid;
    auto dest = b;
    if (!address(to, dest.row, dest.col) || !fits(dest)) return invalid;
    RangeData data(env);
    if (options.values && !options.formulas) {
        auto count_cells = uint64_t(b.rows) * b.cols;
        if (count_cells > 1048576) return std::unexpected(InternalError::SecurityLimit);
        Worksheet reader(*this);
        if (auto r = reader.open(locator); !r) return std::unexpected(r.error());
        data.bounds = b;
        auto buf = data.cells.append_uninitialized(static_cast<std::size_t>(count_cells));
        if (!buf) return std::unexpected(buf.error());
        std::fill_n(*buf, static_cast<std::size_t>(count_cells), Cell{});
        reader.cached_values = true;
        reader.require_cached_formula_values = true;
        if (auto r = reader.scan(b, &data); !r) return std::unexpected(r.error());
    } else {
        if (auto r = read_range(locator, from, data, !options.formulas); !r) return std::unexpected(r.error());
    }
    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());
    if (auto r = source.scan(dest); !r) return std::unexpected(r.error());
    if (options.values || options.formulas) {
        MergeSweep merges(env);
        if (auto r = merges.prepare(source, dest); !r) return std::unexpected(r.error());
        for (std::size_t i = 0; i < data.cells.size(); ++i) {
            if (cancel.requested()) return cancelled;
            const auto& cell = data.cells[i];
            const bool writes_val = (cell.kind == 4 && options.formulas) || (options.values && cell.kind != 0);
            // read_range bounds the entire rectangle to 1,048,576 cells.
            const auto index = static_cast<unsigned>(i);
            auto blocked = merges.advance(dest.row + index / b.cols, index % b.cols, cancel);
            if (!blocked) return std::unexpected(blocked.error());
            if (writes_val && *blocked) return std::unexpected(InternalError::Conflict);
        }
    }
    for (std::size_t i = 0; i < data.cells.size(); ++i) {
        auto& cell = data.cells[i];
        if (!options.formats) cell.apply_style = false;
        if (cell.kind == 4 && options.adjust) {
            auto adjusted = translate(env, data.strings, cell.text, int(dest.row) - int(b.row), int(dest.col) - int(b.col));
            if (!adjusted) return std::unexpected(adjusted.error());
            cell.text = *adjusted;
        }
    }
    const Matrix m{dest.row, dest.col, b.rows, b.cols, 0, data.cells.data(),
        [](const void* src, unsigned i) noexcept { return static_cast<const Cell*>(src)[i]; }};
    Patch patch(source);
    auto count = static_cast<unsigned>(data.cells.size());
    if (auto r = patch.merge(m, count, !options.formats, &options); !r) return std::unexpected(r.error());
    Writer stripped(env);
    auto xml = patch.invalidate(*this, writer, stripped);
    if (!xml) return std::unexpected(xml.error());
    if (auto r = install_sheet(writer, source.uri, *xml, &source.part); !r) return std::unexpected(r.error());
    return count;
}
} // namespace ox
