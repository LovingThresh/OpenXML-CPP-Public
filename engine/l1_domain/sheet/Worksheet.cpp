#include "Worksheet.hpp"
#include "../XmlWriter.hpp"
#include "../tx/PackageRoot.hpp"
#include <openxml/compat/Charconv.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ox::sheet {
using Event = opc::Event;
using Kind = Event::Kind;

bool address(Text ref, unsigned& row, unsigned& col) noexcept {
    col = 0;
    while (!ref.empty()) {
        char ch = ref.front();
        if (ch >= 'a' && ch <= 'z') ch -= 'a' - 'A';
        if (ch < 'A' || ch > 'Z') break;
        col = col * 26 + (ch - 'A' + 1);
        if (col > max_cols) return false;
        ref.remove_prefix(1);
    }
    if (!col || ref.starts_with('0') || !number(ref, row) || !row || row > max_rows) return false;
    --row;
    --col;
    return true;
}

bool parse_range(Text ref, CellRange& b) noexcept {
    auto sep = ref.find(':');
    if (!address(ref.substr(0, sep), b.row, b.col)) return false;
    unsigned row = b.row, col = b.col;
    if (sep != Text::npos && !address(ref.substr(sep + 1), row, col)) return false;
    if (row < b.row || col < b.col) return false;
    b.rows = row - b.row + 1;
    b.cols = col - b.col + 1;
    return true;
}

auto keep(SlabArena& arena, Text s) noexcept -> Expected<Text> {
    if (s.empty()) return Text{};
    auto mem = arena.take(s.size(), 1);
    if (!mem) return std::unexpected(mem.error());
    return Text(static_cast<char*>(std::memcpy(*mem, s.data(), s.size())), s.size());
}

static bool spreadsheet(const Event& e) noexcept {
    return e.ns() == "http://schemas.openxmlformats.org/spreadsheetml/2006/main" ||
           e.ns() == "http://purl.oclc.org/ooxml/spreadsheetml/main";
}

// Compare the actual input as well as generation. Replacing a directory
// entry (or restoring a savepoint) can reuse the same generation.
static const Blob& source_blob(const opc::Part& part) noexcept {
    return std::visit([](const auto& value) -> const Blob& {
        if constexpr (requires { value.frame; }) return value.frame;
        else if constexpr (requires { value.bytes; }) return value.bytes;
        else return value.xml;
    }, part.content);
}

auto WorkbookDirectory::acquire(const Document& doc, Cancel token) noexcept
    -> Expected<SharedPage<WorkbookDirectory>> {
    if (token.requested()) return cancelled;
    auto& root = *doc.parts_;
    auto bi = root.find("xl/workbook.xml");
    if (!bi) return std::unexpected(bi.error());
    auto ri = root.find("xl/_rels/workbook.xml.rels");
    if (!ri) return std::unexpected(ri.error());
    const auto& book = root.items[*bi];
    const auto& rels = root.items[*ri];
    std::lock_guard lock(root.workbook_gate);
    const auto* old = root.workbook.get();
    if (old && old->book_generation == book.generation && old->rels_generation == rels.generation &&
        old->book_source.bytes().data() == source_blob(book).bytes().data() &&
        old->rels_source.bytes().data() == source_blob(rels).bytes().data()) return root.workbook;
    auto wb = book.materialize(root.store, token);
    if (!wb) return std::unexpected(wb.error());
    auto links = rels.materialize(root.store, token);
    if (!links) return std::unexpected(links.error());
    SharedPage<WorkbookDirectory> page;
    auto built = page.initialize(doc.env.memory);
    if (!built) return std::unexpected(built.error());
    auto& dir = **built;
    dir.book_generation = book.generation;
    dir.rels_generation = rels.generation;
    dir.book_source = source_blob(book);
    dir.rels_source = source_blob(rels);
    if (auto r = dir.parse(doc.env.memory, wb->text(), links->text(), token); !r)
        return std::unexpected(r.error());
    root.workbook = page;
    return page;
}

auto WorkbookDirectory::parse(EnvAllocator& memory, Text workbook, Text rels, Cancel token) noexcept
    -> Expected<void> {
    opc::XmlPull book;
    if (auto r = book.open(memory, workbook, {.cancel=token}); !r) return r;
    bool in_sheets = false;
    for (;;) {
        auto e = book.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind != Kind::Start || !spreadsheet(*e)) continue;
        if (e->depth == 2) {
            in_sheets = e->local() == "sheets";
            if (e->local() == "calcPr") {
                const auto flag = e->attr("fullCalcOnLoad");
                full_calc_on_load = flag == "1" || flag == "true";
            }
        }
        if (!in_sheets || e->depth != 3 || e->local() != "sheet") continue;
        Text id = e->attr("http://schemas.openxmlformats.org/officeDocument/2006/relationships\x1f" "id");
        if (id.empty()) id = e->attr("http://purl.oclc.org/ooxml/officeDocument/relationships\x1f" "id");
        auto rid = keep(arena, id);
        auto name = keep(arena, e->attr("name"));
        if (!rid || !name || !sheets.push({*name, *rid, {}, id.empty()})) return budget;
    }
    RowIndex ids(memory);
    auto key = [&](uint32_t i) { return sheets[i].rid; };
    if (!ids.index_text(sheets.size(), key) ||
        !names.index_text(sheets.size(), [&](auto i) { return sheets[i].name; })) return budget;

    opc::XmlPull lpull;
    if (auto r = lpull.open(memory, rels, {.cancel=token}); !r) return r;
    for (;;) {
        auto e = lpull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind != Kind::Start || e->depth != 2 || e->local() != "Relationship" ||
            e->ns() != "http://schemas.openxmlformats.org/package/2006/relationships") continue;
        auto type = e->attr("Type");
        constexpr Text rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/";
        constexpr Text strict = "http://purl.oclc.org/ooxml/officeDocument/relationships/";
        if (type.starts_with(rel)) type.remove_prefix(rel.size());
        else if (type.starts_with(strict)) type.remove_prefix(strict.size());
        else continue;
        if (type == "calcChain" && e->attr("TargetMode") != "External") has_calc_chain = true;
        if (type != "worksheet" && type != "sharedStrings" && type != "styles") continue;
        auto path = e->attr("Target");
        Text base = "xl/";
        if (path.starts_with('/')) { base = {}; path.remove_prefix(1); }
        else if (path.starts_with("../")) { base = {}; path.remove_prefix(3); }
        else if (path.starts_with("./")) path.remove_prefix(2);
        auto idx = ids.find_text(e->attr("Id"), key);
        const bool bad = path.empty() || e->attr("TargetMode") == "External";
        if (type == "worksheet") {
            if (idx != UINT32_MAX && (bad || !sheets[idx].uri.empty())) sheets[idx].malformed = true;
            if (bad) continue;
        } else if (bad || !(type == "styles" ? styles : strings).empty()) return malformed;
        auto mem = arena.take(base.size() + path.size(), 1);
        if (!mem) return std::unexpected(mem.error());
        auto* p = static_cast<char*>(*mem);
        if (!base.empty()) std::memcpy(p, base.data(), base.size());
        std::memcpy(p + base.size(), path.data(), path.size());
        const Text uri(p, base.size() + path.size());
        if (type == "worksheet") {
            if (idx != UINT32_MAX) sheets[idx].uri = uri;
            if (!links.push({uri, idx})) return budget;
        } else (type == "styles" ? styles : strings) = uri;
    }
    return uris.index_text(sheets.size(), [&](auto i) { return sheets[i].uri; });
}

auto Worksheet::open(Text locator) noexcept -> Expected<void> {
    if (locator.empty()) return invalid;
    if (!doc.packaged()) {
        if (locator != "sheet:0") return stale;
        auto source = doc.sheet_snapshot(snapshot);
        if (!source) return std::unexpected(source.error());
        xml = *source;
        return {};
    }
    uint32_t target = UINT32_MAX;
    if (locator.starts_with("sheet:") && !number(locator.substr(6), target)) return stale;
    auto page = WorkbookDirectory::acquire(doc, doc.cancel);
    if (!page) return std::unexpected(page.error());
    const auto& dir = *page->get();
    target = std::min(target, dir.names.find_text(locator, [&](auto i) { return dir.sheets[i].name; }));
    if (target >= dir.sheets.size()) return stale;
    const auto& entry = dir.sheets[target];
    if (entry.malformed) return malformed;
    if (entry.uri.empty()) return stale;
    // A worksheet can survive a structural edit of its document.
    auto u = keep(arena, entry.uri), n = keep(arena, entry.name);
    auto sst = keep(arena, dir.strings), styles = keep(arena, dir.styles);
    if (!u || !n || !sst || !styles) return budget;
    uri = *u;
    name = *n;
    sst_uri = *sst;
    styles_uri = *styles;
    auto source = doc.part(uri, doc.cancel);
    if (!source) return std::unexpected(source.error());
    part = std::move(*source);
    xml = part.text();
    return {};
}

// A group can start outside the edited rectangle. Do not break an array
// or a shared formula by changing a follower whose master is in another row.
auto check_formula_group(Text type, Text ref, std::span<const CellRange> targets) noexcept -> Expected<void> {
    if (type != "shared" && type != "array" && type != "dataTable") return {};
    if (ref.empty() && type == "shared") return {}; // only the master declares the range
    CellRange group;
    if (!parse_range(ref, group)) return malformed;
    for (const auto& target : targets) {
        if (target.row < group.row + group.rows && group.row < target.row + target.rows &&
            target.col < group.col + group.cols && group.col < target.col + target.cols)
            return std::unexpected(InternalError::Conflict);
    }
    return {};
}

auto Worksheet::check_formula_groups(CellRange target) const noexcept -> Expected<void> {
    return check_formula_groups(std::span<const CellRange>(&target, 1));
}

auto Worksheet::check_formula_groups(std::span<const CellRange> targets) const noexcept -> Expected<void> {
    if (!doc.packaged() || (!xml.contains("array") && !xml.contains("shared") &&
        !xml.contains("dataTable") && !xml.contains("&#"))) return {};
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, xml, {.cancel=doc.cancel}); !r) return r;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) return {};
        if (e->kind != Kind::Start || e->local() != "f" || !spreadsheet(*e)) continue;
        if (auto r = check_formula_group(e->attr("t"), e->attr("ref"), targets); !r) return r;
    }
}

auto Worksheet::load_merges(Vec<CellRange>& out, CellRange window) const noexcept -> Expected<void> {
    out.clear();
    if (!doc.packaged() || !xml.contains("mergeCell")) return {};
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, xml, {.cancel = doc.cancel}); !r) return r;
    bool in_merges = false;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) return {};
        if (e->kind == Kind::Start && spreadsheet(*e)) {
            if (e->depth == 2 && e->local() == "mergeCells") in_merges = true;
            else if (in_merges && e->depth == 3 && e->local() == "mergeCell") {
                CellRange cr{};
                if (parse_range(e->attr("ref"), cr) &&
                    cr.row < window.row + window.rows && window.row < cr.row + cr.rows &&
                    cr.col < window.col + window.cols && window.col < cr.col + cr.cols) {
                    if (auto r = out.push(cr); !r) return r;
                }
            }
        } else if (e->kind == Kind::End && spreadsheet(*e) && e->depth == 2 && e->local() == "mergeCells") {
            in_merges = false;
        }
    }
}

bool Worksheet::is_merged_slave(std::span<const CellRange> merges, unsigned row, unsigned col) noexcept {
    for (const auto& m : merges) {
        if (row >= m.row && row < m.row + m.rows && col >= m.col && col < m.col + m.cols) {
            if (row != m.row || col != m.col) return true;
        }
    }
    return false;
}

auto Worksheet::check_merged_cell(unsigned row, unsigned col) const noexcept -> Expected<void> {
    Vec<CellRange> merges(doc.env.memory, Budget::staging);
    if (auto r = load_merges(merges); !r) return r;
    if (is_merged_slave({merges.data(), merges.size()}, row, col)) return std::unexpected(InternalError::Conflict);
    return {};
}

auto Worksheet::formats() const noexcept -> Expected<unsigned> {
    if (!doc.packaged()) return 65490;
    if (styles_uri.empty()) return 1;
    auto styles = doc.part(styles_uri, doc.cancel);
    if (!styles) return std::unexpected(styles.error());
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, styles->text(), {.cancel=doc.cancel}); !r) return std::unexpected(r.error());
    unsigned count = 0;
    bool xfs = false;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) return std::max(1u, count);
        if (e->kind != Kind::Start || !spreadsheet(*e)) continue;
        if (e->depth == 2) xfs = e->local() == "cellXfs";
        if (xfs && e->depth == 3 && e->local() == "xf") ++count;
    }
}

// Concatenate only plain and rich-text runs. Phonetic annotations are not values.
auto read_sheet_string(opc::XmlPull& pull, unsigned depth, String& out) noexcept -> Expected<void> {
    bool run = false, text = false;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) return malformed;
        if (e->kind == Kind::End && e->depth == depth) return {};
        if (e->kind == Kind::Start) {
            if (e->depth == depth + 1) run = spreadsheet(*e) && e->local() == "r";
            text = spreadsheet(*e) && e->local() == "t" && e->depth == depth + (run ? 2 : 1);
        } else if (e->kind == Kind::End) text = false;
        else if (text) {
            if (auto r = pull.append_text(*e, out); !r) return r;
        }
    }
}

static auto save_string(SlabArena& store, const String& s) noexcept -> Expected<Text> {
    return keep(store, s.size() ? Text(s.data(), s.size()) : Text{});
}

auto Worksheet::load_shared(SlabArena& store) noexcept -> Expected<void> {
    if (sst_uri.empty()) return malformed;
    auto strings = doc.part(sst_uri, doc.cancel);
    if (!strings) return std::unexpected(strings.error());
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, strings->text(), {.cancel=doc.cancel}); !r) return r;
    String value(doc.env.memory, Budget::staging);
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) return {};
        if (e->kind != Kind::Start || e->depth != 2 || e->local() != "si" || !spreadsheet(*e)) continue;
        value.clear();
        if (auto r = read_sheet_string(pull, e->depth, value); !r) return r;
        auto text = save_string(store, value);
        if (!text) return std::unexpected(text.error());
        if (auto r = shared.push(*text); !r) return r;
    }
}

auto Worksheet::read_cell(opc::XmlPull& pull, const Event& start, RangeData& dest, Cell& cell) noexcept -> Expected<void> {
    auto type = start.attr("t");
    const bool sst = type == "s", boolean = type == "b", error = type == "e";
    const bool literal = type == "inlineStr" || type == "str" || type == "d";
    String value(doc.env.memory, Budget::staging);
    bool active = false, formula = false, saw_formula = false, saw_value = false;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) return malformed;
        if (e->kind == Kind::End && e->depth == start.depth) break;
        if (e->kind == Kind::End) active = false;
        if (e->kind == Kind::Start && e->depth == start.depth + 1 && spreadsheet(*e)) {
            if (e->local() == "f") {
                saw_formula = true;
                if (!cached_values) {
                    if (e->attr("t") == "shared" || e->attr("t") == "array") return std::unexpected(InternalError::Conflict);
                    formula = active = true;
                    if (!value.push('=')) return budget;
                }
            } else if (!formula && e->local() == "v") {
                saw_value = true;
                active = true;
            } else if (!formula && e->local() == "is") {
                if (auto r = read_sheet_string(pull, e->depth, value); !r) return r;
            }
        }
        if (active && e->kind == Kind::Text) {
            if (auto r = pull.append_text(*e, value); !r) return r;
        }
    }
    if (cached_values && require_cached_formula_values && saw_formula && !saw_value) {
        return std::unexpected(InternalError::Conflict);
    }
    Text raw = value.size() ? Text(value.data(), value.size()) : Text{};
    if (formula || literal || error) {
        auto saved = keep(dest.strings, raw);
        if (!saved) return std::unexpected(saved.error());
        cell.text = *saved;
        cell.kind = formula ? 4 : error ? 5 : 2;
        if (cell.kind == 5)
            for (unsigned i = 1; i <= 7; ++i) if (errors[i] == raw) cell.error = i;
    } else if (sst) {
        unsigned i{};
        if (!batch_shared && !shared.size()) {
            if (auto r = load_shared(dest.strings); !r) return r;
        }
        const auto& table = batch_shared ? *batch_shared : shared;
        if (!number(raw, i) || i >= table.size()) return malformed;
        cell.kind = 2;
        cell.text = table[i];
    } else if (!raw.empty() && boolean) {
        if (raw != "0" && raw != "1" && raw != "true" && raw != "false") return malformed;
        cell.kind = 3;
        cell.boolean = raw == "1" || raw == "true";
    } else if (!raw.empty()) {
        cell.kind = 1;
        auto [end, ec] = openxml::numeric::from_chars(raw.data(), raw.data() + raw.size(), cell.number);
        if (ec != std::errc{} || end != raw.data() + raw.size() || !std::isfinite(cell.number)) return malformed;
    }
    return {};
}

auto Worksheet::scan(CellRange b, RangeData* dest, Vec<SlotAttributes>* attributes,
                     std::span<const RequestedCell> requested) noexcept -> Expected<void> {
    const bool sparse = !requested.empty();
    if (sparse && !dest) return invalid;
    numeric_value = {};
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, xml, {.cancel=doc.cancel}); !r) return r;
    unsigned depth = doc.packaged() ? 2 : 1, next_col = 0;
    bool inside = false, selected = false;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Text) continue;
        if (e->kind == Kind::End) {
            if (inside && e->depth == depth) {
                if (!insert) insert = offset(e->bytes);
                inside = false;
            } else if (selected && e->depth == depth + 1) {
                if (!dest && !rows[rows.size()-1].insert) rows[rows.size()-1].insert = offset(e->bytes);
                selected = false;
            }
            continue;
        }
        if (e->depth == 1 && (!spreadsheet(*e) || (doc.packaged() && e->local() != "worksheet"))) return malformed;
        if (!spreadsheet(*e)) continue;
        if (e->depth == depth && e->local() == "dimension") {
            if (!parse_range(e->attr("ref"), extent)) return malformed;
            if (!data.empty() || !dimension.empty()) return malformed;
            dimension = e->bytes;
        } else if (e->depth == depth && e->local() == "sheetData") {
            if (!data.empty()) return malformed;
            inside = true;
            data = e->bytes;
            auto name = data.substr(1, data.find_first_of(" \t\r\n/>") - 1);
            if (!name.ends_with("sheetData")) return malformed;
            prefix = name.substr(0, name.size() - Text("sheetData").size());
        } else if (inside && e->depth == depth + 1 && e->local() == "row") {
            unsigned index = next_row + 1;
            if (!e->attr("r").empty() && !number(e->attr("r"), index)) return malformed;
            if (index <= next_row || index > max_rows) return malformed;
            next_row = index;
            --index;
            if (index >= b.row + b.rows && !insert) insert = offset(e->bytes);
            if (index < b.row || index >= b.row + b.rows) {
                if (auto skip = pull.opaque(*e); !skip) return std::unexpected(skip.error());
                continue;
            }
            selected = true;
            next_col = 0;
            if (!dest && !rows.push({index, e->bytes, slots.size(), 0, 0})) return budget;
        } else if (selected && e->depth == depth + 2) {
            Row* row = dest ? nullptr : &rows[rows.size()-1];
            if (e->local() != "c") {
                if (row && !row->insert) row->insert = offset(e->bytes);
                continue;
            }
            unsigned r = next_row - 1, col = next_col;
            if (!e->attr("r").empty() && !address(e->attr("r"), r, col)) return malformed;
            if (r != next_row - 1 || col < next_col || col >= max_cols) return malformed;
            next_col = col + 1;
            if (col >= b.col + b.cols && row && !row->insert) row->insert = offset(e->bytes);
            // Sparse requests are sorted by address, including overlapping
            // ranges. Decode a selected cell once, then fan out its value.
            if (sparse) {
                while (!requested.empty() && (requested.front().row < r ||
                       (requested.front().row == r && requested.front().col < col))) requested = requested.subspan(1);
            }
            if (col < b.col || col >= b.col + b.cols ||
                (sparse && (requested.empty() || requested.front().row != r || requested.front().col != col))) {
                if (auto skip = pull.opaque(*e); !skip) return std::unexpected(skip.error());
                continue;
            }
            unsigned style{};
            if (!e->attr("s").empty() && !number(e->attr("s"), style)) return malformed;
            if (dest) {
                const auto slot = sparse ? requested.front().slot : std::size_t(r - b.row) * b.cols + col - b.col;
                if (slot >= dest->cells.size()) return invalid;
                Cell& cell = dest->cells[slot];
                cell.style = style;
                cell.apply_style = !e->attr("s").empty();
                if (auto result = read_cell(pull, *e, *dest, cell); !result) return result;
                while (!requested.empty() && requested.front().row == r && requested.front().col == col) {
                    if (requested.front().slot >= dest->cells.size()) return invalid;
                    dest->cells[requested.front().slot] = cell;
                    requested = requested.subspan(1);
                }
            } else {
                if (attributes && !attributes->push({!e->attr("s").empty(), e->attr("t") == "s"})) return budget;
                // The unprefixed v inherits the checked spreadsheet namespace
                // from c. Reject formulas, extra children, escapes and mixed
                // content. The general patcher handles all other shapes.
                const bool numeric = b.rows == 1 && b.cols == 1 && doc.packaged() &&
                    e->bytes.starts_with("<c") && e->bytes.find_first_of(" \t\r\n/>") == 2 &&
                    (e->attr("t").empty() || e->attr("t") == "n");
                auto raw = pull.opaque(*e);
                if (!raw) return std::unexpected(raw.error());
                if (row->insert) return malformed;
                if (numeric) {
                    auto value = raw->bytes.substr(e->bytes.size());
                    constexpr Text start = "<v>", end = "</v></c>";
                    if (value.starts_with(start) && value.ends_with(end)) {
                        value.remove_prefix(start.size());
                        value.remove_suffix(end.size());
                        if (value.find_first_not_of("0123456789.+-Ee") == Text::npos) numeric_value = value;
                    }
                }
                if (!slots.push({col, style, raw->bytes})) return budget;
                ++row->count;
            }
        }
    }
    if (data.empty()) return malformed;
    return {};
}

namespace {
int compare_name(Text a, Text b) noexcept {
    if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
    for (std::size_t i = 0; i < a.size(); ++i) {
        char ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<char>(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<char>(cb + ('a' - 'A'));
        if (ca != cb) return ca < cb ? -1 : 1;
    }
    return 0;
}

bool eq_ascii_ci(Text a, Text b) noexcept {
    return compare_name(a, b) == 0;
}

bool is_alpha(char c) noexcept { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool is_digit(char c) noexcept { return c >= '0' && c <= '9'; }
bool is_ident_char(char c) noexcept {
    return is_alpha(c) || is_digit(c) || c == '_' || c == '.' || static_cast<unsigned char>(c) >= 128;
}

bool ranges_intersect(CellRange a, CellRange b) noexcept {
    return a.row < b.row + b.rows && b.row < a.row + a.rows &&
           a.col < b.col + b.cols && b.col < a.col + a.cols;
}

bool is_volatile_or_dynamic_fn(Text name) noexcept {
    if (name.size() > 6 && eq_ascii_ci(name.substr(0, 6), "_xlfn.")) name.remove_prefix(6);
    constexpr Text kNames[] = {"INDIRECT", "OFFSET", "INDEX", "CHOOSE", "NOW", "TODAY", "RAND", "RANDBETWEEN"};
    for (Text k : kNames) {
        if (eq_ascii_ci(name, k)) return true;
    }
    return false;
}

bool is_bool_literal(Text name) noexcept {
    return eq_ascii_ci(name, "TRUE") || eq_ascii_ci(name, "FALSE");
}

bool parse_a1_token(Text f, std::size_t pos, unsigned& out_row, unsigned& out_col, std::size_t& out_end) noexcept {
    std::size_t j = pos;
    if (j < f.size() && f[j] == '$') ++j;
    const std::size_t col_start = j;
    while (j < f.size() && is_alpha(f[j]) && j - col_start < 3) ++j;
    const std::size_t col_end = j;
    if (col_end == col_start) return false;
    if (j < f.size() && f[j] == '$') ++j;
    const std::size_t row_start = j;
    while (j < f.size() && is_digit(f[j]) && j - row_start < 7) ++j;
    const std::size_t row_end = j;
    if (row_end == row_start) return false;
    char buf[12];
    const std::size_t clen = col_end - col_start;
    const std::size_t rlen = row_end - row_start;
    if (clen + rlen > sizeof(buf)) return false;
    std::memcpy(buf, f.data() + col_start, clen);
    std::memcpy(buf + clen, f.data() + row_start, rlen);
    if (!address({buf, clen + rlen}, out_row, out_col)) return false;
    out_end = row_end;
    return true;
}

bool parse_col_letters(Text s, unsigned& col0) noexcept {
    if (s.empty() || s.size() > 3) return false;
    unsigned c = 0;
    for (char ch : s) {
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - ('a' - 'A'));
        if (ch < 'A' || ch > 'Z') return false;
        c = c * 26 + static_cast<unsigned>(ch - 'A' + 1);
        if (c > max_cols) return false;
    }
    col0 = c - 1;
    return true;
}

// A reference is consumed exactly once, including its optional sheet name.
// Unknown dependencies widen invalidation for this formula and its dependents.
// Allocation and cancellation errors must never turn into conservative hits.
template<class Emit>
auto visit_references(Text expr, String& unquoted, Emit emit, Cancel cancel) noexcept -> Expected<bool> {
    if (expr.empty()) return true; // e.g. a shared formula follower
    const auto end_token = [&](std::size_t pos) noexcept {
        return pos == expr.size() || (!is_ident_char(expr[pos]) && expr[pos] != '(' && expr[pos] != '!');
    };
    for (std::size_t i = 0; i < expr.size();) {
        if (cancel.requested()) return cancelled;
        const char ch = expr[i];
        if (ch == '"') {
            ++i;
            while (i < expr.size()) {
                if (cancel.requested()) return cancelled;
                if (expr[i++] != '"') continue;
                if (i == expr.size() || expr[i] != '"') break;
                ++i;
            }
            continue;
        }
        if (ch == '[' || ch == '\\') return true;
        if ((i && is_ident_char(expr[i-1])) || !(is_ident_char(ch) || ch == '$' || ch == '\'')) {
            ++i;
            continue;
        }

        Text qualifier;
        std::size_t start = i, token_end = i;
        if (ch == '\'') {
            unquoted.clear();
            ++start;
            while (start < expr.size()) {
                if (cancel.requested()) return cancelled;
                const char c = expr[start++];
                if (c == '\'') {
                    if (start == expr.size() || expr[start] != '\'') break;
                    ++start;
                }
                if (!unquoted.push(c)) return budget;
            }
            if (!unquoted.size() || start == expr.size() || expr[start++] != '!') return true;
            qualifier = {unquoted.data(), unquoted.size()};
        } else {
            while (token_end < expr.size() && is_ident_char(expr[token_end])) {
                if (cancel.requested()) return cancelled;
                ++token_end;
            }
            if (token_end != i && token_end < expr.size() && expr[token_end] == '!') {
                qualifier = expr.substr(i, token_end - i);
                start = token_end + 1;
            }
        }

        unsigned r1{}, c1{}, r2{}, c2{};
        std::size_t end{};
        CellRange ref{};
        if (parse_a1_token(expr, start, r1, c1, end) && end_token(end)) {
            r2 = r1;
            c2 = c1;
            if (end < expr.size() && expr[end] == ':') {
                if (!parse_a1_token(expr, end + 1, r2, c2, end) || !end_token(end)) return true;
            }
            if (r1 > r2) std::swap(r1, r2);
            if (c1 > c2) std::swap(c1, c2);
            ref = {r1, c1, r2 - r1 + 1, c2 - c1 + 1};
        } else {
            // Whole rows and columns are single rectangles, even with a qualifier.
            end = start;
            auto axis = [&](bool row, unsigned& index) noexcept {
                if (end < expr.size() && expr[end] == '$') ++end;
                const auto first = end;
                while (end < expr.size() && end - first < (row ? 7u : 3u) &&
                       (row ? is_digit(expr[end]) : is_alpha(expr[end]))) ++end;
                const auto token = expr.substr(first, end - first);
                if (!row) return parse_col_letters(token, index);
                if (!number(token, index) || !index || index > max_rows) return false;
                --index;
                return true;
            };
            const auto first = start + (start < expr.size() && expr[start] == '$' ? 1u : 0u);
            const bool row = first < expr.size() && is_digit(expr[first]);
            unsigned lo{}, hi{};
            if (axis(row, lo) && end < expr.size() && expr[end] == ':') {
                ++end;
                if (!axis(row, hi) || !end_token(end)) return true;
                if (lo > hi) std::swap(lo, hi);
                ref = row ? CellRange{lo, 0, hi - lo + 1, max_cols}
                          : CellRange{0, lo, max_rows, hi - lo + 1};
            } else {
                if (!qualifier.empty()) return true; // sheet-local name
                if (token_end == i) { ++i; continue; }
                const auto token = expr.substr(i, token_end - i);
                if (token_end < expr.size() && expr[token_end] == '(') {
                    if (is_volatile_or_dynamic_fn(token)) return true;
                } else if (!is_digit(ch) && ch != '.' && !is_bool_literal(token)) {
                    return true; // defined name
                }
                i = token_end;
                continue;
            }
        }
        auto unknown = emit(ref, qualifier);
        if (!unknown || *unknown) return unknown;
        i = end;
    }
    return false;
}

auto strip_t_attr(Text open_tag, String& out) noexcept -> Expected<void> {
    out.clear();
    const std::size_t gt = open_tag.find('>');
    if (gt == Text::npos) return malformed;
    const Text head = open_tag.substr(0, gt);
    std::size_t pos = head.find_first_of(" \t\r\n");
    if (pos == Text::npos) {
        if (!out.append(open_tag.data(), open_tag.size())) return budget;
        return {};
    }
    while (pos < head.size()) {
        const auto key = head.find_first_not_of(" \t\r\n", pos);
        if (key == Text::npos || head[key] == '/') break;
        const auto split = head.find_first_of("= \t\r\n", key);
        if (split == Text::npos) break;
        const auto quote = head.find_first_of("\"'", split);
        if (quote == Text::npos) break;
        const auto endq = head.find(head[quote], quote + 1);
        if (endq == Text::npos) break;
        if (head.substr(key, split - key) == "t") {
            const Text val = head.substr(quote + 1, endq - quote - 1);
            if (val == "str" || val == "b" || val == "e" || val == "n" || val == "d") {
                if (!out.append(open_tag.data(), pos) ||
                    !out.append(open_tag.data() + endq + 1, open_tag.size() - (endq + 1))) {
                    return budget;
                }
                return {};
            }
        }
        pos = endq + 1;
    }
    if (!out.append(open_tag.data(), open_tag.size())) return budget;
    return {};
}
} // namespace

auto resolve_sheet_name_by_uri(const Document& doc, Text ws_uri, String& out_name,
                               uint32_t& out_index, Cancel cancel) noexcept -> Expected<bool> {
    out_name.clear();
    out_index = 0;
    if (!doc.packaged()) return false;
    auto page = WorkbookDirectory::acquire(doc, cancel);
    if (!page) {
        if (page.error() == InternalError::Stale) return false;
        return std::unexpected(page.error());
    }
    const auto& dir = *page->get();
    auto idx = dir.uris.find_text(ws_uri, [&](auto i) { return dir.sheets[i].uri; });
    if (idx == UINT32_MAX) return false;
    auto name = dir.sheets[idx].name;
    if (!out_name.append(name.data(), name.size())) return budget;
    out_index = idx;
    return true;
}

namespace {
struct FormulaCell {
    unsigned row{}, col{};
    std::size_t c_start{}, c_open_end{}, c_end{};
    std::size_t v_start{Text::npos}, v_end{Text::npos};
    bool has_v{}, dirty{};
};
struct Node {
    std::size_t sheet, cell;
};
struct PointEdge {
    unsigned row, col;
    Node to;
};
struct RangeEdge {
    CellRange ref, bounds;
    Node to;
};
struct SheetState {
    Text uri, name, pending, previous;
    std::span<const CellRange> edits;
    bool invalidate_all{};
    bool invalidate_shared_strings{};
    const WorkbookDirectory::Link* link{};
    Writer* result{};
    Blob blob;
    Vec<CellRange> owned_edits;
    Vec<FormulaCell> fcells;
    Vec<PointEdge> points;
    Vec<RangeEdge> ranges;
    bool strip{}, cached{};
    explicit SheetState(Environment& env) noexcept
        : owned_edits(env.memory, Budget::staging),
          fcells(env.memory, Budget::staging), points(env.memory, Budget::staging),
          ranges(env.memory, Budget::staging) {}
};

// Median nodes form a balanced tree in-place. Empty subtrees have zero
// height. Shrink the bounds as edges fire so a large fan-out of whole-column
// references doesn't have to be visited again for every newly dirty cell.
void include_range(CellRange& box, CellRange r) noexcept {
    if (!r.rows) return;
    if (!box.rows) { box = r; return; }
    const auto bottom = std::max(box.row + box.rows, r.row + r.rows);
    const auto right = std::max(box.col + box.cols, r.col + r.cols);
    box.row = std::min(box.row, r.row);
    box.col = std::min(box.col, r.col);
    box.rows = bottom - box.row;
    box.cols = right - box.col;
}

struct Dependencies {
    Vec<SheetState>& sheets;
    Cancel cancel;
    Vec<std::size_t> names;
    Vec<Node> queue;
    String unquoted;
    Dependencies(Environment& env, Vec<SheetState>& states, Cancel token) noexcept
        : sheets(states), cancel(token), names(env.memory, Budget::staging),
          queue(env.memory, Budget::staging), unquoted(env.memory, Budget::staging) {}

    auto index_names() noexcept -> Expected<void> {
        if (!names.reserve(sheets.size())) return budget;
        for (std::size_t i = 0; i < sheets.size(); ++i) {
            if (cancel.requested()) return cancelled;
            if (!names.push(i)) return budget;
        }
        return sort_index(names, [&](auto a, auto b) noexcept {
            return compare_name(sheets[a].name, sheets[b].name) < 0;
        }, cancel);
    }

    auto mark(Node node) noexcept -> Expected<void> {
        auto& sheet = sheets[node.sheet];
        auto& cell = sheet.fcells[node.cell];
        if (cell.dirty) return {};
        cell.dirty = true;
        sheet.strip |= cell.has_v;
        return queue.push(node);
    }

    auto index_formula(Node node, Text expr) noexcept -> Expected<void> {
        auto emit = [&](CellRange ref, Text qualifier) noexcept -> Expected<bool> {
            auto source = node.sheet;
            if (!qualifier.empty() && !eq_ascii_ci(qualifier, sheets[source].name)) {
                auto* end = names.data() + names.size();
                auto* it = std::lower_bound(names.data(), end, qualifier, [&](auto i, Text value) noexcept {
                    return compare_name(sheets[i].name, value) < 0;
                });
                if (it == end || !eq_ascii_ci(sheets[*it].name, qualifier)) return true;
                source = *it;
            }
            auto& sheet = sheets[source];
            if (ref.rows == 1 && ref.cols == 1) {
                if (!sheet.points.push({ref.row, ref.col, node})) return budget;
            } else if (!sheet.ranges.push({ref, ref, node})) return budget;
            return false;
        };
        auto unknown = visit_references(expr, unquoted, emit, cancel);
        if (!unknown) return std::unexpected(unknown.error());
        if (*unknown) return mark(node);
        return {};
    }

    // A null query builds the tree. Other visits prune disjoint boxes,
    // then retire each satisfied edge without ever expanding its rectangle.
    auto visit(std::span<RangeEdge> tree, const CellRange* query) noexcept -> Expected<void> {
        if (tree.empty()) return {};
        if (cancel.requested()) return cancelled;
        const auto mid = tree.size() / 2;
        auto& edge = tree[mid];
        if (query) {
            if (!edge.bounds.rows || !ranges_intersect(edge.bounds, *query)) return {};
            if (edge.ref.rows && ranges_intersect(edge.ref, *query)) {
                if (auto r = mark(edge.to); !r) return r;
                edge.ref = {};
            }
        }
        edge.bounds = edge.ref;
        for (auto child : {tree.first(mid), tree.subspan(mid + 1)}) {
            if (child.empty()) continue;
            if (auto r = visit(child, query); !r) return r;
            include_range(edge.bounds, child[child.size() / 2].bounds);
        }
        return {};
    }

    auto query(SheetState& sheet, CellRange dirty) noexcept -> Expected<void> {
        if (cancel.requested()) return cancelled;
        if (sheet.points.size()) {
            auto* end = sheet.points.data() + sheet.points.size();
            auto* it = std::lower_bound(sheet.points.data(), end, dirty, [](const PointEdge& e, CellRange key) {
                return e.row < key.row || (e.row == key.row && e.col < key.col);
            });
            for (; it != end && it->row < dirty.row + dirty.rows; ++it) {
                if (cancel.requested()) return cancelled;
                if (it->col >= dirty.col + dirty.cols) {
                    if (dirty.rows == 1) break;
                    continue;
                }
                if (it->col >= dirty.col) {
                    if (auto r = mark(it->to); !r) return r;
                }
            }
        }
        return visit({sheet.ranges.data(), sheet.ranges.size()}, &dirty);
    }

    auto propagate() noexcept -> Expected<void> {
        for (std::size_t i = 0; i < sheets.size(); ++i) {
            auto& sheet = sheets[i];
            if (cancel.requested()) return cancelled;
            if (auto r = sort_index(sheet.points, [](const PointEdge& a, const PointEdge& b) noexcept {
                    return a.row < b.row || (a.row == b.row && a.col < b.col);
                }, cancel); !r) return r;
            if (auto r = sort_index(sheet.ranges, [](const RangeEdge& a, const RangeEdge& b) noexcept {
                    return a.ref.row < b.ref.row || (a.ref.row == b.ref.row && a.ref.col < b.ref.col);
                }, cancel); !r) return r;
            if (auto r = visit({sheet.ranges.data(), sheet.ranges.size()}, nullptr); !r) return r;
            for (auto range : sheet.edits) {
                if (auto r = query(sheet, range); !r) return r;
            }
        }
        // Copy the node before querying: mark() can reallocate the queue.
        for (std::size_t head = 0; head < queue.size(); ++head) {
            const auto node = queue[head];
            auto& sheet = sheets[node.sheet];
            const auto& fc = sheet.fcells[node.cell];
            if (auto r = query(sheet, {fc.row, fc.col, 1, 1}); !r) return r;
        }
        return {};
    }
};

auto propagate_formula_changes(Document&, HybridTxEngine*, Vec<SheetState>&, Cancel,
                               const WorkbookDirectory* = nullptr) noexcept -> Expected<void>;

// Typed edits supply the changed ranges. A raw worksheet supplies its old
// XML instead. A name or shared-string replacement has no local cell range.
auto invalidate_caches(Document& doc, HybridTxEngine* writer, Text edited_uri, Text edited_sheet,
                       std::span<const CellRange> edited_ranges, Cancel cancel, Text pending,
                       Writer* result, Text previous, bool all, bool shared_strings = false) noexcept -> Expected<void> {
    if (result) result->clear();
    if (edited_ranges.empty() && previous.empty() && !all && !shared_strings) return {};
    Vec<SheetState> states(doc.env.memory, Budget::staging);
    SharedPage<WorkbookDirectory> page;
    if (doc.packaged()) {
        auto acquired = WorkbookDirectory::acquire(doc, cancel);
        if (acquired) page = std::move(*acquired);
        else if (acquired.error() != InternalError::Stale) return std::unexpected(acquired.error());
    }
    const auto* dir = page.get();
    bool found = false;
    if (dir) {
        if (!states.reserve(dir->links.size())) return budget;
        for (std::size_t i = 0; i < dir->links.size(); ++i) {
            if (cancel.requested()) return cancelled;
            const auto& link = dir->links[i];
            SheetState st(doc.env);
            st.uri = link.uri;
            st.link = &link;
            st.invalidate_all = all;
            st.invalidate_shared_strings = shared_strings;
            if (link.sheet != UINT32_MAX) st.name = dir->sheets[link.sheet].name;
            if (st.uri == edited_uri) {
                found = true;
                st.edits = edited_ranges;
                st.pending = pending;
                st.previous = previous;
                st.result = result;
            }
            if (!states.push(std::move(st))) return budget;
        }
    }
    if (!found && !all && !shared_strings) {
        if (pending.empty()) return {};
        SheetState st(doc.env);
        st.uri = edited_uri;
        st.name = edited_sheet;
        st.previous = previous;
        st.edits = edited_ranges;
        st.pending = pending;
        st.result = result;
        if (!states.push(std::move(st))) return budget;
    }
    return propagate_formula_changes(doc, writer, states, cancel, dir);
}

} // namespace

auto invalidate_workbook_formula_caches(Document& doc, HybridTxEngine* writer, Text edited_uri,
                                        Text edited_sheet, std::span<const CellRange> edited_ranges,
                                        Cancel cancel, Text pending, Writer* result) noexcept -> Expected<void> {
    return invalidate_caches(doc, writer, edited_uri, edited_sheet, edited_ranges, cancel, pending, result, {}, false);
}

auto invalidate_replaced_sheet(Document& doc, Text uri, Text previous, Text pending, Writer& result,
                               Cancel cancel) noexcept -> Expected<void> {
    return invalidate_caches(doc, nullptr, uri, {}, {}, cancel, pending, &result, previous, false);
}

auto invalidate_all_formula_caches(Document& doc, Cancel cancel) noexcept -> Expected<void> {
    return invalidate_caches(doc, nullptr, {}, {}, {}, cancel, {}, nullptr, {}, true);
}

auto invalidate_shared_string_caches(Document& doc, Cancel cancel) noexcept -> Expected<void> {
    return invalidate_caches(doc, nullptr, {}, {}, {}, cancel, {}, nullptr, {}, false, true);
}

// The batch already resolved the workbook and its relationships. Seed all
// edited ranges together, including cross-sheet references between reports.
auto write_worksheet_batch(Document& candidate, std::span<const SheetEdit> sheets, Cancel cancel) noexcept
    -> Expected<void> {
    Vec<SheetState> states(candidate.env.memory, Budget::staging);
    if (!states.reserve(sheets.size())) return budget;
    for (const auto& sheet : sheets) {
        if (cancel.requested()) return cancelled;
        SheetState state(candidate.env);
        state.uri = sheet.uri;
        state.name = sheet.name;
        state.pending = sheet.xml;
        state.edits = sheet.ranges;
        if (!states.push(std::move(state))) return budget;
    }
    return propagate_formula_changes(candidate, nullptr, states, cancel);
}

namespace {
// A row-major cursor over the original bytes. The dependency scan and the
// two-way merge for raw writes interpret implicit addresses identically.
struct FormulaCursor {
    opc::XmlPull pull;
    Text xml, formula, value, type, inline_str;
    unsigned depth{2}, next_row{}, next_col{};
    bool in_data{}, in_row{};
    FormulaCell cell{};

    auto open(Document& doc, Text source, Cancel token) noexcept -> Expected<void> {
        xml = source;
        return pull.open(doc.env.memory, xml, {.cancel = token});
    }
    auto raw() const noexcept -> Text { return xml.substr(cell.c_start, cell.c_end - cell.c_start); }
    auto key() const noexcept -> uint64_t { return uint64_t(cell.row) * max_cols + cell.col; }

    auto next(String* expression) noexcept -> Expected<bool> {
        formula = value = type = inline_str = {};
        bool in_cell = false, in_formula = false, in_inline = false;
        std::size_t f_start{}, is_start{};
        if (expression) expression->clear();
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) return false;
            if (e->kind == Kind::Text) {
                if (in_formula && expression) {
                    if (auto r = pull.append_text(*e, *expression); !r) return std::unexpected(r.error());
                }
                continue;
            }
            if (!spreadsheet(*e)) continue;
            const auto offset = static_cast<std::size_t>(e->bytes.data() - xml.data());
            if (e->kind == Kind::End) {
                const auto end = offset + e->bytes.size();
                if (in_formula && e->depth == depth + 3) {
                    formula = xml.substr(f_start, end - f_start);
                    in_formula = false;
                } else if (in_inline && e->depth == depth + 3) {
                    inline_str = xml.substr(is_start, end - is_start);
                    in_inline = false;
                } else if (in_cell && e->depth == depth + 3 && e->local() == "v") {
                    cell.v_end = end;
                    cell.has_v = true;
                    value = xml.substr(cell.v_start, end - cell.v_start);
                } else if (in_cell && e->depth == depth + 2) {
                    cell.c_end = end;
                    return true;
                } else if (in_row && e->depth == depth + 1) in_row = false;
                else if (in_data && e->depth == depth) in_data = false;
                continue;
            }
            if (e->depth == 1 && e->local() == "sheetData") depth = 1;
            if (e->depth == depth && e->local() == "sheetData") {
                in_data = true;
            } else if (in_data && e->depth == depth + 1 && e->local() == "row") {
                unsigned row = next_row + 1;
                if (!e->attr("r").empty() && !number(e->attr("r"), row)) return malformed;
                if (row <= next_row || row > max_rows) return malformed;
                next_row = row;
                next_col = 0;
                in_row = true;
            } else if (in_row && e->depth == depth + 2 && e->local() == "c") {
                cell = {};
                cell.row = next_row - 1;
                cell.col = next_col;
                if (!e->attr("r").empty() && !address(e->attr("r"), cell.row, cell.col)) return malformed;
                if (cell.row != next_row - 1 || cell.col < next_col || cell.col >= max_cols) return malformed;
                next_col = cell.col + 1;
                type = e->attr("t");
                if (type.empty()) type = "n";
                cell.c_start = offset;
                cell.c_open_end = offset + e->bytes.size();
                in_cell = true;
            } else if (in_cell && e->depth == depth + 3) {
                if (e->local() == "f") {
                    if (!formula.empty()) return malformed;
                    f_start = offset;
                    in_formula = true;
                } else if (e->local() == "is") {
                    is_start = offset;
                    in_inline = true;
                } else if (e->local() == "v") {
                    if (cell.has_v) return malformed;
                    cell.v_start = offset;
                }
            }
        }
    }
};

auto record_edit(Vec<CellRange>& edits, const FormulaCell& cell) noexcept -> Expected<void> {
    if (edits.size()) {
        auto& last = edits[edits.size() - 1];
        if (last.row == cell.row && last.col + last.cols == cell.col) {
            ++last.cols;
            return {};
        }
    }
    return edits.push({cell.row, cell.col, 1, 1});
}

auto scan_formulas(Document& doc, Dependencies& graph, std::size_t si, Text ws_xml) noexcept -> Expected<void> {
    auto& st = graph.sheets[si];
    const Cancel cancel = graph.cancel;
    const bool diff = !st.previous.empty();
    const bool scan_sst = st.invalidate_shared_strings;
    // An input-only worksheet can still be the source of a cross-sheet change.
    constexpr std::size_t chunk = 64u << 10;
    for (std::size_t offset = 0; !diff && !scan_sst; offset += chunk) {
        if (cancel.requested()) return cancelled;
        const auto window = ws_xml.substr(offset, chunk + 1);
        if (window.contains("<f") || window.contains(":f")) break;
        if (window.size() <= chunk) return {};
    }
    FormulaCursor current, previous;
    if (auto r = current.open(doc, ws_xml, cancel); !r) return r;
    Expected<bool> have_old = false;
    if (diff) {
        if (auto r = previous.open(doc, st.previous, cancel); !r) return r;
        have_old = previous.next(nullptr);
    }
    String expression(doc.env.memory, Budget::staging);
    for (;;) {
        auto more = current.next(&expression);
        if (!more) return std::unexpected(more.error());
        if (!have_old) return std::unexpected(have_old.error());
        while (*have_old && (!*more || previous.key() < current.key())) {
            if (auto r = record_edit(st.owned_edits, previous.cell); !r) return r;
            have_old = previous.next(nullptr);
            if (!have_old) return std::unexpected(have_old.error());
        }
        if (!*more) break;
        auto& cell = current.cell;
        bool stale_formula = false;
        if (diff) {
            const bool matched = *have_old && previous.key() == current.key();
            if (!matched || previous.type != current.type || previous.formula != current.formula ||
                previous.value != current.value || previous.inline_str != current.inline_str) {
                if (auto r = record_edit(st.owned_edits, cell); !r) return r;
                // A newly supplied cache belongs to this input. If a changed
                // formula carries its old value through, invalidate it too.
                if (!matched || previous.value != current.value) cell.has_v = false;
                else stale_formula = previous.formula != current.formula;
            }
            if (matched) have_old = previous.next(nullptr);
        } else if (scan_sst && current.type == "s") {
            if (auto r = record_edit(st.owned_edits, cell); !r) return r;
        }
        if (current.formula.empty()) continue;
        st.cached |= cell.has_v;
        const Node node{si, st.fcells.size()};
        if (!st.fcells.push(cell)) return budget;
        if (st.invalidate_all || stale_formula) {
            if (auto r = graph.mark(node); !r) return r;
        } else {
            const Text formula = expression.size() ? Text(expression.data(), expression.size()) : Text{};
            if (auto r = graph.index_formula(node, formula); !r) return r;
        }
    }
    if (diff || scan_sst) st.edits = {st.owned_edits.data(), st.owned_edits.size()};
    return {};
}

auto propagate_formula_changes(Document& doc, HybridTxEngine* writer, Vec<SheetState>& states,
                               Cancel cancel, const WorkbookDirectory* dir) noexcept -> Expected<void> {
    bool dirty = false;
    for (std::size_t i = 0; i < states.size(); ++i)
        dirty |= states[i].invalidate_all || states[i].invalidate_shared_strings ||
                 !states[i].edits.empty() || !states[i].previous.empty();
    if (dirty) {
        Dependencies graph(doc.env, states, cancel);
        if (auto r = graph.index_names(); !r) return r;
        for (std::size_t si = 0; si < states.size(); ++si) {
            if (cancel.requested()) return cancelled;
            auto& st = states[si];
            const opc::Part* source = nullptr;
            if (st.pending.empty()) {
                if (dir && st.link && !st.invalidate_shared_strings) {
                    auto part = dir->formula_source(doc, *st.link);
                    if (!part) {
                        if (part.error() == InternalError::Stale) continue;
                        return std::unexpected(part.error());
                    }
                    if (!*part) continue;
                    source = *part;
                }
                auto blob = source ? source->materialize(doc.env.blobs, cancel) : doc.part(st.uri, cancel);
                if (!blob) return std::unexpected(blob.error());
                st.blob = std::move(*blob);
            }
            const auto xml = st.pending.empty() ? st.blob.text() : st.pending;
            if (auto r = scan_formulas(doc, graph, si, xml); !r) return r;
            if (source && !st.fcells.size()) dir->remember_formula_free(*st.link, *source);
            if (!st.cached) st.blob = {};
        }
        // A raw edit outside cells (e.g. a view setting) is not a value edit.
        bool inputs_changed = false;
        for (std::size_t i = 0; i < states.size(); ++i)
            inputs_changed |= states[i].invalidate_all || !states[i].edits.empty();
        if (!inputs_changed) return {};
        if (auto r = graph.propagate(); !r) return r;
        if (dir && dir->has_calc_chain && !dir->full_calc_on_load && graph.queue.size()) {
            // Keep the original chain and its OPC relationships intact, but
            // tell the consumer to rebuild calculation state on the next load.
            if (auto r = doc.set_workbook_view(writer, false, {}, false, {}, true, true); !r)
                return std::unexpected(r.error());
        }
    }
    for (std::size_t si = 0; si < states.size(); ++si) {
        if (cancel.requested()) return cancelled;
        auto& st = states[si];
        st.points = Vec<PointEdge>(doc.env.memory, Budget::staging);
        st.ranges = Vec<RangeEdge>(doc.env.memory, Budget::staging);
        if (!st.strip) st.blob = {};
    }

    // Each edited or invalidated sheet is installed exactly once.
    for (std::size_t si = 0; si < states.size(); ++si) {
        if (cancel.requested()) return cancelled;
        auto& st = states[si];
        if (!st.strip) {
            if (!st.pending.empty() && !st.result) {
                if (auto r = doc.write_xml(writer, st.uri, st.pending, cancel); !r) return r;
            }
            continue;
        }

        const Text ws_xml = st.pending.empty() ? st.blob.text() : st.pending;
        Writer local(doc.env);
        auto& out = st.result ? *st.result : local;
        out.reserve(ws_xml.size());
        std::size_t cursor = 0;
        String new_open(doc.env.memory, Budget::staging);
        for (std::size_t fi = 0; fi < st.fcells.size(); ++fi) {
            if (cancel.requested()) return cancelled;
            const auto& fc = st.fcells[fi];
            if (!fc.dirty || !fc.has_v) continue;
            out << ws_xml.substr(cursor, fc.c_start - cursor);
            if (auto r = strip_t_attr(ws_xml.substr(fc.c_start, fc.c_open_end - fc.c_start), new_open); !r) return r;
            out << Text(new_open.data(), new_open.size())
                << ws_xml.substr(fc.c_open_end, fc.v_start - fc.c_open_end)
                << ws_xml.substr(fc.v_end, fc.c_end - fc.v_end);
            cursor = fc.c_end;
        }
        out << ws_xml.substr(cursor);
        if (!out.good()) return budget;
        if (!st.result) {
            if (auto r = doc.write_xml(writer, st.uri, out.text(), cancel); !r) return r;
        }
    }
    return {};
}
} // namespace
} // namespace ox::sheet
