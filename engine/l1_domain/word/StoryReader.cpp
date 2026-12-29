/**
 * @file StoryReader.cpp
 * @brief Bounded-memory O(1) streaming WordprocessingML story reader and single-story read query.
 */

#include "WordXml.hpp"
#include "ox/WordStoryCursor.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <new>

#if OPENXML_ENABLE_WORD
namespace ox::word {
namespace {

constexpr uint64_t kDefaultMaxZipBytes = 2ULL << 30;
constexpr uint64_t kDefaultMaxRelBytes = 4ULL << 20;
constexpr uint64_t kDefaultMaxPartBytes = 2ULL << 30;
constexpr uint64_t kDefaultMaxGroupBytes = 4ULL << 20;
constexpr uint64_t kDefaultMaxParserBytes = 16ULL << 20;
constexpr unsigned kDefaultMaxXmlDepth = 256u;
constexpr std::size_t kChunkBytes = 16u * 1024u;

constexpr uint32_t kScopeBody = 0u;
constexpr uint32_t kScopeHeader = 1u;
constexpr uint32_t kScopeFooter = 2u;
constexpr uint32_t kScopeFootnote = 3u;
constexpr uint32_t kScopeEndnote = 4u;
constexpr uint32_t kScopeComment = 5u;

constexpr uint32_t kStepParagraph = 0u;
constexpr uint32_t kStepEof = 1u;
constexpr uint32_t kStepWindowEnd = 2u;

struct StorySpec {
    uint32_t scope{};
    Text wire_name{};
    Text rel_kind{};
    Text root_elem{};
    Text record_elem{};
};

constexpr std::array<StorySpec, 6> kStorySpecs{{
    {kScopeBody, "body", "officeDocument", "document", "body"},
    {kScopeHeader, "header", "header", "hdr", {}},
    {kScopeFooter, "footer", "footer", "ftr", {}},
    {kScopeFootnote, "footnote", "footnotes", "footnotes", "footnote"},
    {kScopeEndnote, "endnote", "endnotes", "endnotes", "endnote"},
    {kScopeComment, "comment", "comments", "comments", "comment"},
}};

const StorySpec* story_spec(uint32_t scope) noexcept {
    return scope < kStorySpecs.size() ? &kStorySpecs[scope] : nullptr;
}

bool parse_story_selector(Text raw, uint32_t& out_scope, uint32_t& out_index, bool& has_index) noexcept {
    out_scope = 0;
    out_index = 0;
    has_index = false;
    if (raw.empty()) return false;
    Text name = raw;
    if (auto colon = raw.find(':'); colon != Text::npos) {
        name = raw.substr(0, colon);
        Text idx_text = raw.substr(colon + 1u);
        if (!number(idx_text, out_index)) return false;
        has_index = true;
    }
    if (equal(name, "body") || equal(name, "document")) {
        out_scope = kScopeBody;
        return true;
    }
    if (equal(name, "header") || equal(name, "headers")) {
        out_scope = kScopeHeader;
        return true;
    }
    if (equal(name, "footer") || equal(name, "footers")) {
        out_scope = kScopeFooter;
        return true;
    }
    if (equal(name, "footnote") || equal(name, "footnotes")) {
        out_scope = kScopeFootnote;
        return true;
    }
    if (equal(name, "endnote") || equal(name, "endnotes")) {
        out_scope = kScopeEndnote;
        return true;
    }
    if (equal(name, "comment") || equal(name, "comments")) {
        out_scope = kScopeComment;
        return true;
    }
    return false;
}

Text normalize_part_uri(Text raw) noexcept {
    if (!raw.empty() && raw.front() == '/') raw.remove_prefix(1u);
    return raw;
}

bool is_office_rel_type(Text type, Text kind) noexcept {
    const auto slash = type.rfind('/');
    if (slash == Text::npos) return false;
    const Text base = type.substr(0, slash);
    return (base == office || base == strict_office) && type.substr(slash + 1u) == kind;
}

void split_attr_name(const char* raw, Text& ns, Text& local) noexcept {
    if (!raw) {
        ns = {};
        local = {};
        return;
    }
    const Text full(raw);
    const auto sep = full.find('\x1f');
    if (sep == Text::npos) {
        ns = {};
        local = full;
        return;
    }
    ns = full.substr(0, sep);
    local = full.substr(sep + 1u);
}

Text find_attr(const char* const* atts, Text want_ns, Text want_local, bool allow_unqualified = false) noexcept {
    if (!atts) return {};
    for (std::size_t i = 0; atts[i] && atts[i + 1]; i += 2u) {
        Text ns, local;
        split_attr_name(atts[i], ns, local);
        if (local == want_local && (ns == want_ns || (allow_unqualified && ns.empty()))) {
            return Text(atts[i + 1]);
        }
    }
    return {};
}

// Resolves a distinct relationship target in document order from a .rels XML blob.
auto resolve_story_from_rels(Environment& env, SlabArena& arena, Text owner_uri, Text rels_xml,
                             Text rel_kind, uint32_t part_index, Text requested_uri,
                             Text& out_uri, Cancel cancel) noexcept -> Expected<void> {
    out_uri = {};
    Text dir, rels_path;
    if (auto r = word_dir_and_rels_uri(arena, owner_uri, dir, rels_path); !r) return std::unexpected(r.error());

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, rels_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());

    Vec<Text> seen(env.memory, Budget::staging);
    bool saw_root = false;
    const Text req_norm = normalize_part_uri(requested_uri);

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind != opc::Event::Kind::Start) continue;
        if (ev->depth == 1u) {
            if (ev->ns() != rels || ev->local() != "Relationships") return bad_xml;
            saw_root = true;
            continue;
        }
        if (ev->depth != 2u || ev->ns() != rels || ev->local() != "Relationship") continue;
        const Text type = ev->attr("Type");
        if (!is_office_rel_type(type, rel_kind)) continue;
        const Text target = ev->attr("Target");
        const Text mode = ev->attr("TargetMode");
        if (equal(mode, "External") || target.empty() || target.find('#') != Text::npos) {
            return bad_xml;
        }
        auto resolved = resolve_relative_uri(arena, dir, target);
        if (!resolved) return std::unexpected(resolved.error());
        if (resolved->empty()) return bad_xml;
        const Text norm = normalize_part_uri(*resolved);
        bool dup = false;
        for (std::size_t i = 0; i < seen.size(); ++i) {
            if (seen[i] == norm) {
                dup = true;
                break;
            }
        }
        if (dup) continue;
        if (!seen.push(norm)) return budget;
        if (!req_norm.empty()) {
            if (norm == req_norm) {
                out_uri = norm;
                return {};
            }
        } else if (seen.size() - 1u == part_index) {
            out_uri = norm;
            return {};
        }
    }
    if (!saw_root) return bad_xml;
    return stale;
}

struct TextChunk {
    uint32_t next{none};
    uint32_t off{};
    uint32_t len{};
};

struct StoredParagraph {
    uint64_t ordinal{};
    uint32_t table_depth{};
    uint32_t textbox_depth{};
    uint32_t para_id_off{};
    uint32_t para_id_len{};
    uint32_t record_id_off{};
    uint32_t record_id_len{};
    uint32_t first_chunk{none};
    uint32_t last_chunk{none};
};

struct ActiveParagraph {
    unsigned depth{};
    uint32_t out_index{none};
    unsigned text_depth{none};
};

// Shared streaming projector for both file-backed WordStoryReaderCursor and Document::read_word_story.
struct StoryProjector {
    Environment& env;
    const StorySpec& spec;
    opc::StreamXmlReader xml;
    Text part_uri{};
    uint64_t offset{};
    uint32_t limit{};
    uint64_t max_group_bytes{kDefaultMaxGroupBytes};

    Vec<ActiveParagraph> active;
    Vec<StoredParagraph> queue;
    Vec<TextChunk> chunks;
    std::size_t queue_head{};
    String text_pool;
    String id_pool;
    String cur_record_id;
    String out_para_id;
    String out_record_id;
    String out_text;

    uint64_t paragraphs_scanned{};
    uint64_t paragraphs_read{};
    uint64_t group_bytes{};
    uint32_t table_depth{};
    uint32_t textbox_depth{};
    unsigned excluded_depth{none};
    bool inside_record{};
    bool found_container{};
    uint64_t skip_remaining{};
    uint64_t skip_done{};
    bool saw_root{};
    bool failed{};
    InternalError sticky_err{InternalError::InvalidXml};
    bool eof_fed{};
    bool done{};
    bool window_ended{};
    bool lookahead{};
    uint64_t peak_parser_bytes{};

    StoryProjector(Environment& e, const StorySpec& s, const WordStoryReaderConfig& cfg, Text uri) noexcept
        : env(e),
          spec(s),
          part_uri(uri),
          offset(cfg.offset),
          limit(cfg.limit),
          max_group_bytes(cfg.max_paragraph_group_bytes ? cfg.max_paragraph_group_bytes : kDefaultMaxGroupBytes),
          active(e.memory, Budget::staging),
          queue(e.memory, Budget::staging),
          chunks(e.memory, Budget::staging),
          text_pool(e.memory, Budget::staging),
          id_pool(e.memory, Budget::staging),
          cur_record_id(e.memory, Budget::staging),
          out_para_id(e.memory, Budget::staging),
          out_record_id(e.memory, Budget::staging),
          out_text(e.memory, Budget::staging) {}

    auto init_xml() noexcept -> Expected<void> {
        opc::StreamXmlCallbacks cbs{};
        cbs.ctx = this;
        cbs.on_start = &StoryProjector::on_start_thunk;
        cbs.on_end = &StoryProjector::on_end_thunk;
        cbs.on_text = &StoryProjector::on_text_thunk;
        return xml.open(env.memory, cbs, kDefaultMaxParserBytes, kDefaultMaxXmlDepth);
    }

    void capture_peak() noexcept {
        const uint64_t p = xml.peak_bytes();
        if (p > peak_parser_bytes) peak_parser_bytes = p;
    }

    void record_failure(InternalError err) noexcept {
        capture_peak();
        failed = true;
        sticky_err = err;
        xml.abort(err);
    }

    bool charge(std::size_t bytes) noexcept {
        if (bytes > max_group_bytes || group_bytes > max_group_bytes - bytes) {
            record_failure(InternalError::SecurityLimit);
            return false;
        }
        group_bytes += bytes;
        return true;
    }

    void clear_group_buffers() noexcept {
        queue.clear();
        chunks.clear();
        queue_head = 0;
        text_pool.clear();
        id_pool.clear();
        group_bytes = 0;
    }

    bool has_ready_paragraph() const noexcept {
        return active.size() == 0 && queue_head < queue.size();
    }

    auto pop_ready(WordStoryParagraphData& out) noexcept -> Expected<void> {
        const StoredParagraph& p = queue[queue_head];
        out_para_id.clear();
        out_record_id.clear();
        out_text.clear();
        const Text ids = id_pool.size() ? Text(id_pool.data(), id_pool.size()) : Text{};
        const Text tp = text_pool.size() ? Text(text_pool.data(), text_pool.size()) : Text{};
        if (p.para_id_len && !out_para_id.append(ids.data() + p.para_id_off, p.para_id_len)) return budget;
        if (p.record_id_len && !out_record_id.append(ids.data() + p.record_id_off, p.record_id_len)) return budget;
        for (uint32_t ci = p.first_chunk; ci != none; ci = chunks[ci].next) {
            const TextChunk& ch = chunks[ci];
            if (ch.len && !out_text.append(tp.data() + ch.off, ch.len)) return budget;
        }
        out.ordinal = p.ordinal;
        out.table_depth = p.table_depth;
        out.textbox_depth = p.textbox_depth;
        out.scope = spec.scope;
        out.part_uri = part_uri;
        out.paragraph_id = out_para_id.size() ? Text(out_para_id.data(), out_para_id.size()) : Text{};
        out.record_id = out_record_id.size() ? Text(out_record_id.data(), out_record_id.size()) : Text{};
        out.text = out_text.size() ? Text(out_text.data(), out_text.size()) : Text{};
        ++queue_head;
        if (queue_head >= queue.size()) clear_group_buffers();
        return {};
    }

    void append_text_active(Text t) noexcept {
        if (t.empty() || active.size() == 0) return;
        const uint32_t out_idx = active[active.size() - 1u].out_index;
        if (out_idx == none) return;
        if (!charge(t.size())) return;
        StoredParagraph& sp = queue[out_idx];
        const uint32_t off = static_cast<uint32_t>(text_pool.size());
        const uint32_t len = static_cast<uint32_t>(t.size());
        if (!text_pool.append(t.data(), t.size())) {
            record_failure(InternalError::BudgetExceeded);
            return;
        }
        if (sp.last_chunk != none && chunks[sp.last_chunk].off + chunks[sp.last_chunk].len == off) {
            chunks[sp.last_chunk].len += len;
            return;
        }
        const uint32_t ci = static_cast<uint32_t>(chunks.size());
        if (!chunks.push(TextChunk{none, off, len})) {
            record_failure(InternalError::BudgetExceeded);
            return;
        }
        if (sp.last_chunk == none) sp.first_chunk = ci;
        else chunks[sp.last_chunk].next = ci;
        sp.last_chunk = ci;
    }

    void begin_paragraph(unsigned depth, const char* const* atts) noexcept {
        if (active.size() == 0 && queue_head >= queue.size()) clear_group_buffers();
        const uint64_t ord = paragraphs_scanned++;
        bool in_window = false;
        if (ord >= offset) {
            if (skip_remaining > 0) {
                --skip_remaining;
                ++skip_done;
            } else {
                in_window = (limit == 0 || (ord - offset) < limit);
            }
        }
        uint32_t out_idx = none;
        if (in_window) {
            const Text para_id = find_attr(atts, word14, "paraId");
            const Text rec_id = cur_record_id.size() ? Text(cur_record_id.data(), cur_record_id.size()) : Text{};
            if (!charge(sizeof(WordStoryParagraphData)) || !charge(para_id.size()) || !charge(rec_id.size())) {
                return;
            }
            const uint32_t pid_off = static_cast<uint32_t>(id_pool.size());
            if (!para_id.empty() && !id_pool.append(para_id.data(), para_id.size())) {
                record_failure(InternalError::BudgetExceeded);
                return;
            }
            const uint32_t rid_off = static_cast<uint32_t>(id_pool.size());
            if (!rec_id.empty() && !id_pool.append(rec_id.data(), rec_id.size())) {
                record_failure(InternalError::BudgetExceeded);
                return;
            }
            out_idx = static_cast<uint32_t>(queue.size());
            StoredParagraph sp{};
            sp.ordinal = ord;
            sp.table_depth = table_depth;
            sp.textbox_depth = textbox_depth;
            sp.para_id_off = pid_off;
            sp.para_id_len = static_cast<uint32_t>(para_id.size());
            sp.record_id_off = rid_off;
            sp.record_id_len = static_cast<uint32_t>(rec_id.size());
            if (!queue.push(sp)) {
                record_failure(InternalError::BudgetExceeded);
                return;
            }
        }
        ActiveParagraph frame{};
        frame.depth = depth;
        frame.out_index = out_idx;
        frame.text_depth = none;
        if (!active.push(frame)) {
            record_failure(InternalError::BudgetExceeded);
            return;
        }
        // An exact last page needs a real EOF check. Stop at the next
        // selected start tag without consuming its potentially large text.
        if (lookahead && in_window) xml.suspend();
    }

    void on_start(Text ns, Text local, unsigned depth, const char* const* atts) noexcept {
        if (failed) return;
        const bool is_word = word_ns(ns);
        if (depth == 0) {
            if (!is_word || local != spec.root_elem) {
                record_failure(InternalError::InvalidXml);
                return;
            }
            saw_root = true;
            inside_record = spec.record_elem.empty();
            found_container = (spec.scope != kScopeBody);
            return;
        }
        if (is_word && depth == 1 && !spec.record_elem.empty() && local == spec.record_elem) {
            if (spec.scope == kScopeBody && found_container) {
                record_failure(InternalError::InvalidXml);
                return;
            }
            inside_record = true;
            found_container = true;
            cur_record_id.clear();
            const Text id = find_attr(atts, ns, "id", true);
            if (!id.empty() && !cur_record_id.append(id.data(), id.size())) {
                record_failure(InternalError::BudgetExceeded);
            }
            return;
        }
        if (!inside_record || excluded_depth != none) return;

        if ((is_word && (local == "del" || local == "moveFrom")) ||
            (ns == compatibility && local == "Choice")) {
            excluded_depth = depth;
            return;
        }
        if (is_word) {
            if (local == "tbl") {
                ++table_depth;
            } else if (local == "txbxContent") {
                ++textbox_depth;
            } else if (local == "p") {
                begin_paragraph(depth, atts);
                return;
            }
        }
        if (active.size() == 0) return;
        auto& frame = active[active.size() - 1u];
        if (is_word) {
            if (local == "t") frame.text_depth = depth;
            else if (local == "tab") append_text_active("\t");
            else if (local == "br" || local == "cr") append_text_active("\n");
        }
    }

    void on_end(Text ns, Text local, unsigned depth) noexcept {
        if (failed) return;
        const bool is_word = word_ns(ns);
        if (is_word && depth == 1 && !spec.record_elem.empty() && local == spec.record_elem) {
            inside_record = false;
            cur_record_id.clear();
            return;
        }
        if (!inside_record) return;
        if (excluded_depth != none) {
            if (depth == excluded_depth) excluded_depth = none;
            return;
        }
        if (is_word) {
            if (local == "tbl" && table_depth > 0) --table_depth;
            if (local == "txbxContent" && textbox_depth > 0) --textbox_depth;
        }
        if (active.size() == 0) return;
        auto& frame = active[active.size() - 1u];
        if (frame.text_depth != none && depth == frame.text_depth) {
            frame.text_depth = none;
        }
        if (depth == frame.depth) {
            active.truncate(active.size() - 1u);
            if (active.size() == 0 && (queue_head < queue.size() || (skip_remaining == 0 && skip_done > 0))) {
                xml.suspend();
            }
        }
    }

    void on_text(Text utf8, unsigned depth) noexcept {
        if (failed || !inside_record || excluded_depth != none || active.size() == 0) return;
        const auto& frame = active[active.size() - 1u];
        if (frame.text_depth != none && depth == frame.text_depth + 1u) {
            append_text_active(utf8);
        }
    }

    static void on_start_thunk(void* ctx, Text ns, Text local, unsigned depth, const char* const* atts) noexcept {
        static_cast<StoryProjector*>(ctx)->on_start(ns, local, depth, atts);
    }
    static void on_end_thunk(void* ctx, Text ns, Text local, unsigned depth) noexcept {
        static_cast<StoryProjector*>(ctx)->on_end(ns, local, depth);
    }
    static void on_text_thunk(void* ctx, Text utf8, unsigned depth) noexcept {
        static_cast<StoryProjector*>(ctx)->on_text(utf8, depth);
    }

    auto finish_eof() noexcept -> Expected<void> {
        capture_peak();
        xml.close();
        if (!saw_root || !found_container) {
            failed = true;
            sticky_err = InternalError::InvalidXml;
            return std::unexpected(sticky_err);
        }
        done = true;
        return {};
    }
};

} // namespace
} // namespace ox::word

namespace ox {

struct WordStoryReaderCursor::Impl {
    Environment& env;
    WordStoryReaderConfig cfg{};
    opc::StreamZipReader zip;
    SlabArena uri_arena;
    Text resolved_uri{};
    word::StoryProjector proj;
    char chunk[word::kChunkBytes]{};
    bool entry_closed{};

    Impl(Environment& e, const word::StorySpec& spec, const WordStoryReaderConfig& c) noexcept
        : env(e),
          cfg(c),
          uri_arena(e.memory, Budget::staging),
          proj(e, spec, c, {}) {}

    ~Impl() { close(); }

    void close() noexcept {
        proj.capture_peak();
        proj.xml.close();
        if (!entry_closed) {
            zip.close_entry();
            entry_closed = true;
        }
        zip.close();
    }

    auto fail_sticky(InternalError err) noexcept -> std::unexpected<InternalError> {
        proj.failed = true;
        proj.sticky_err = err;
        close();
        return std::unexpected(err);
    }

    auto pump_until_ready(Cancel cancel) noexcept -> Expected<bool> {
        while (!proj.has_ready_paragraph()) {
            if (proj.failed) return std::unexpected(proj.sticky_err);
            if (proj.done) return false;
            if (cancel.requested()) return fail_sticky(InternalError::Cancelled);

            if (proj.xml.suspended()) {
                auto r = proj.xml.resume(cancel);
                proj.capture_peak();
                if (!r) return fail_sticky(r.error());
                continue;
            }
            if (proj.eof_fed) {
                if (auto r = proj.finish_eof(); !r) {
                    close();
                    return std::unexpected(r.error());
                }
                close();
                return false;
            }
            std::size_t got = 0;
            auto more = zip.read_chunk(chunk, sizeof(chunk), got, cancel);
            if (!more) return fail_sticky(more.error());
            if (got > 0) {
                auto r = proj.xml.parse_chunk(Text(chunk, got), false, cancel);
                proj.capture_peak();
                if (!r) return fail_sticky(r.error());
            } else {
                proj.eof_fed = true;
                auto r = proj.xml.parse_chunk(Text{}, true, cancel);
                proj.capture_peak();
                if (!r) return fail_sticky(r.error());
            }
        }
        return true;
    }

    uint64_t declared_bytes_cached{};
    uint64_t inflated_bytes_cached{};
    uint64_t zip_bytes_cached{};

    void snapshot_metrics() noexcept {
        proj.capture_peak();
        if (!entry_closed) {
            declared_bytes_cached = zip.current_entry_declared_bytes();
            inflated_bytes_cached = zip.current_entry_inflated_bytes();
        }
        zip_bytes_cached = zip.zip_bytes();
    }
};

WordStoryReaderCursor::~WordStoryReaderCursor() {
    close();
}

void WordStoryReaderCursor::close() noexcept {
    if (impl_ && env_) {
        std::destroy_at(impl_);
        env_->memory.release(Budget::staging, impl_, sizeof(Impl));
        impl_ = nullptr;
    }
}

auto WordStoryReaderCursor::open(Environment& env, Text path, const WordStoryReaderConfig& cfg,
                                 Cancel cancel) noexcept -> Expected<void> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (path.empty() || impl_) return std::unexpected(InternalError::InvalidArgument);
    const auto* spec = word::story_spec(cfg.scope);
    if (!spec) return std::unexpected(InternalError::InvalidArgument);
    if (cfg.scope == word::kScopeBody && cfg.part_index != 0) {
        return std::unexpected(InternalError::Stale);
    }

    auto raw = env.memory.allocate(Budget::staging, sizeof(Impl));
    if (!raw) return std::unexpected(raw.error());
    auto* impl = new (*raw) Impl(env, *spec, cfg);
    env_ = &env;
    impl_ = impl;

    const uint64_t max_zip = cfg.max_zip_bytes ? cfg.max_zip_bytes : word::kDefaultMaxZipBytes;
    const uint64_t max_rel = cfg.max_relationship_bytes ? cfg.max_relationship_bytes : word::kDefaultMaxRelBytes;
    const uint64_t max_part = cfg.max_part_bytes ? cfg.max_part_bytes : word::kDefaultMaxPartBytes;

    if (auto r = impl->zip.open(env.memory, path, max_zip, cancel); !r) {
        const auto err = r.error();
        close();
        return std::unexpected(err);
    }

    String rels_buf(env.memory, Budget::staging);
    if (auto r = impl->zip.read_small_entry("_rels/.rels", max_rel, rels_buf, cancel); !r) {
        const auto err = r.error();
        close();
        return std::unexpected(err);
    }

    Text main_uri;
    if (auto r = word::resolve_story_from_rels(env, impl->uri_arena, "/",
                                               Text(rels_buf.data(), rels_buf.size()),
                                               "officeDocument", 0, {}, main_uri, cancel); !r) {
        const auto err = r.error();
        close();
        return std::unexpected(err);
    }

    Text target_uri = main_uri;
    if (cfg.scope == word::kScopeBody) {
        if (!cfg.part_uri.empty() && word::normalize_part_uri(cfg.part_uri) != main_uri) {
            close();
            return std::unexpected(InternalError::Stale);
        }
    } else {
        Text dir, rels_path;
        if (auto r = word::word_dir_and_rels_uri(impl->uri_arena, main_uri, dir, rels_path); !r) {
            const auto err = r.error();
            close();
            return std::unexpected(err);
        }
        if (!impl->zip.has_entry(rels_path)) {
            close();
            return std::unexpected(InternalError::Stale);
        }
        rels_buf.clear();
        if (auto r = impl->zip.read_small_entry(rels_path, max_rel, rels_buf, cancel); !r) {
            const auto err = r.error();
            close();
            return std::unexpected(err);
        }
        if (auto r = word::resolve_story_from_rels(env, impl->uri_arena, main_uri,
                                                   Text(rels_buf.data(), rels_buf.size()),
                                                   spec->rel_kind, cfg.part_index, cfg.part_uri,
                                                   target_uri, cancel); !r) {
            const auto err = r.error();
            close();
            return std::unexpected(err);
        }
    }

    if (!impl->zip.has_entry(target_uri)) {
        close();
        return std::unexpected(InternalError::Stale);
    }
    if (auto r = impl->zip.open_entry(target_uri, max_part, cancel); !r) {
        const auto err = r.error();
        close();
        return std::unexpected(err);
    }
    impl->resolved_uri = target_uri;
    impl->proj.part_uri = target_uri;
    impl->declared_bytes_cached = impl->zip.current_entry_declared_bytes();
    impl->zip_bytes_cached = impl->zip.zip_bytes();
    if (auto r = impl->proj.init_xml(); !r) {
        const auto err = r.error();
        close();
        return std::unexpected(err);
    }
    return {};
}

auto WordStoryReaderCursor::next(uint32_t& out_step, WordStoryParagraphData& out_para,
                                 Cancel cancel) noexcept -> Expected<void> {
    out_para = {};
    out_step = word::kStepEof;
    if (!impl_) return std::unexpected(InternalError::InvalidArgument);
    if (impl_->proj.failed) return std::unexpected(impl_->proj.sticky_err);
    if (impl_->proj.window_ended) {
        out_step = word::kStepWindowEnd;
        return {};
    }
    if (impl_->proj.done) {
        out_step = word::kStepEof;
        return {};
    }
    if (cancel.requested()) return impl_->fail_sticky(InternalError::Cancelled);

    auto ready = impl_->pump_until_ready(cancel);
    impl_->snapshot_metrics();
    if (!ready) return std::unexpected(ready.error());
    if (!*ready) {
        out_step = impl_->proj.window_ended ? word::kStepWindowEnd : word::kStepEof;
        return {};
    }

    if (auto r = impl_->proj.pop_ready(out_para); !r) return impl_->fail_sticky(r.error());
    impl_->proj.paragraphs_read += 1u;
    out_step = word::kStepParagraph;
    if (impl_->proj.limit > 0 && impl_->proj.paragraphs_read >= impl_->proj.limit) {
        impl_->proj.window_ended = true;
        impl_->snapshot_metrics();
        impl_->close();
    }
    return {};
}

auto WordStoryReaderCursor::skip(uint64_t count, uint64_t& out_skipped, Cancel cancel) noexcept -> Expected<void> {
    out_skipped = 0;
    if (!impl_) return std::unexpected(InternalError::InvalidArgument);
    if (impl_->proj.failed) return std::unexpected(impl_->proj.sticky_err);
    if (impl_->proj.window_ended || impl_->proj.done || count == 0) return {};
    if (cancel.requested()) return impl_->fail_sticky(InternalError::Cancelled);

    uint64_t skipped = 0;
    // Consume any paragraphs already queued first.
    while (skipped < count && impl_->proj.has_ready_paragraph()) {
        WordStoryParagraphData dummy{};
        if (auto r = impl_->proj.pop_ready(dummy); !r) return impl_->fail_sticky(r.error());
        ++skipped;
        impl_->proj.offset += 1u;
    }
    if (skipped >= count) {
        out_skipped = skipped;
        return {};
    }

    const uint64_t want_skip = count - skipped;
    impl_->proj.skip_remaining = want_skip;
    impl_->proj.skip_done = 0;
    while (impl_->proj.skip_remaining > 0) {
        if (impl_->proj.failed) {
            impl_->proj.skip_remaining = 0;
            return std::unexpected(impl_->proj.sticky_err);
        }
        if (impl_->proj.window_ended || impl_->proj.done) break;
        if (cancel.requested()) {
            impl_->proj.skip_remaining = 0;
            return impl_->fail_sticky(InternalError::Cancelled);
        }
        if (impl_->proj.xml.suspended()) {
            auto r = impl_->proj.xml.resume(cancel);
            impl_->snapshot_metrics();
            if (!r) {
                impl_->proj.skip_remaining = 0;
                return impl_->fail_sticky(r.error());
            }
        } else if (impl_->proj.eof_fed) {
            if (auto r = impl_->proj.finish_eof(); !r) {
                impl_->snapshot_metrics();
                impl_->close();
                impl_->proj.skip_remaining = 0;
                return std::unexpected(r.error());
            }
            impl_->snapshot_metrics();
            impl_->close();
            break;
        } else {
            std::size_t got = 0;
            auto more = impl_->zip.read_chunk(impl_->chunk, sizeof(impl_->chunk), got, cancel);
            if (!more) {
                impl_->proj.skip_remaining = 0;
                return impl_->fail_sticky(more.error());
            }
            if (got > 0) {
                auto r = impl_->proj.xml.parse_chunk(Text(impl_->chunk, got), false, cancel);
                impl_->snapshot_metrics();
                if (!r) {
                    impl_->proj.skip_remaining = 0;
                    return impl_->fail_sticky(r.error());
                }
            } else {
                impl_->proj.eof_fed = true;
                auto r = impl_->proj.xml.parse_chunk(Text{}, true, cancel);
                impl_->snapshot_metrics();
                if (!r) {
                    impl_->proj.skip_remaining = 0;
                    return impl_->fail_sticky(r.error());
                }
            }
        }
    }
    const uint64_t newly_skipped = impl_->proj.skip_done;
    impl_->proj.offset += newly_skipped;
    impl_->proj.skip_remaining = 0;
    impl_->proj.skip_done = 0;
    out_skipped = skipped + newly_skipped;
    return {};
}

auto WordStoryReaderCursor::stats() const noexcept -> WordStoryReaderStatsData {
    WordStoryReaderStatsData out{};
    if (!impl_) return out;
    out.paragraphs_read = impl_->proj.paragraphs_read;
    out.paragraphs_scanned = impl_->proj.paragraphs_scanned;
    out.zip_bytes = impl_->zip_bytes_cached;
    out.declared_bytes = impl_->declared_bytes_cached;
    out.inflated_bytes = impl_->inflated_bytes_cached;
    out.peak_parser_bytes = impl_->proj.peak_parser_bytes;
    out.part_uri = impl_->resolved_uri;
    out.scope = impl_->cfg.scope;
    return out;
}

struct WordStoryPageCursor::Impl {
    uint64_t root, revision;
    uint32_t part_index;
    bool explicit_uri;
    Blob source;
    String uri;
    std::size_t position{};
    word::StoryProjector proj;

    Impl(const Document& doc, uint64_t root_id, const word::StorySpec& spec,
         const WordStoryReaderConfig& cfg, bool explicit_part, Blob blob) noexcept
        : root(root_id), revision(doc.revision), part_index(cfg.part_index), explicit_uri(explicit_part),
          source(std::move(blob)), uri(doc.env.memory, Budget::staging), proj(doc.env, spec, cfg, {}) {}

    // StreamXmlReader retains unconsumed bytes from the last chunk while
    // suspended. Only feed fresh bytes after resume has consumed that chunk.
    auto pump(bool peek, Cancel token) noexcept -> Expected<bool> {
        proj.lookahead = peek;
        while (!proj.done) {
            if (token.requested()) return std::unexpected(InternalError::Cancelled);
            if (proj.failed) return std::unexpected(proj.sticky_err);
            if (proj.has_ready_paragraph() || (peek && proj.queue_head < proj.queue.size())) return true;
            if (proj.xml.suspended()) {
                if (auto r = proj.xml.resume(token); !r) return std::unexpected(r.error());
            } else if (proj.eof_fed) {
                if (auto r = proj.finish_eof(); !r) return std::unexpected(r.error());
            } else {
                const auto chunk = source.text().substr(position, word::kChunkBytes);
                position += chunk.size();
                proj.eof_fed = chunk.empty();
                if (auto r = proj.xml.parse_chunk(chunk, proj.eof_fed, token); !r)
                    return std::unexpected(r.error());
            }
        }
        return false;
    }

    auto read(uint32_t limit, WordStoryReadResult& out, Cancel token) noexcept -> Expected<void> {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        if (auto r = word::copy_field(out.strings, proj.part_uri, out.part_uri); !r) return r;
        out.story = proj.spec.wire_name;
        out.scope = proj.spec.scope;
        out.window_end = false;
        out.has_more = false;
        for (;;) {
            const bool full = limit && out.paragraphs.size() == limit;
            auto ready = pump(full, token);
            if (!ready) return std::unexpected(ready.error());
            if (full || !*ready) {
                out.window_end = full;
                out.has_more = *ready;
                return {};
            }
            WordStoryParagraphData p{};
            if (auto r = proj.pop_ready(p); !r) return r;
            p.part_uri = out.part_uri;
            if (auto r = word::copy_field(out.strings, p.paragraph_id, p.paragraph_id); !r) return r;
            if (auto r = word::copy_field(out.strings, p.record_id, p.record_id); !r) return r;
            if (auto r = word::copy_field(out.strings, p.text, p.text); !r) return r;
            if (auto r = out.paragraphs.push(p); !r) return r;
            ++proj.paragraphs_read;
        }
    }
};

WordStoryPageCursor::~WordStoryPageCursor() { close(); }

void WordStoryPageCursor::close() noexcept {
    if (!impl_) return;
    auto& memory = impl_->proj.env.memory;
    std::destroy_at(impl_);
    memory.release(Budget::staging, impl_, sizeof(Impl));
    impl_ = nullptr;
}

uint64_t WordStoryPageCursor::paragraphs_scanned() const noexcept {
    return impl_ ? impl_->proj.paragraphs_scanned : 0;
}

bool WordStoryPageCursor::matches(const ImmutableRenderSnapshot& view, Text story, Text part_uri,
                                  uint64_t offset) const noexcept {
    if (!impl_ || impl_->root != view.root() || impl_->revision != view.image().revision ||
        &impl_->proj.env != &view.image().env || impl_->explicit_uri != !part_uri.empty()) return false;
    const auto& proj = impl_->proj;
    uint32_t scope{}, index{};
    bool has_index{};
    return !proj.done && word::parse_story_selector(story, scope, index, has_index) &&
           scope == proj.spec.scope && index == impl_->part_index &&
           (part_uri.empty() || word::normalize_part_uri(part_uri) == proj.part_uri) &&
           offset >= proj.offset && offset - proj.offset == proj.paragraphs_read;
}

auto WordStoryPageCursor::open(const ImmutableRenderSnapshot& view, Text story, Text part_uri,
                               uint64_t offset, Cancel token) noexcept -> Expected<void> {
    if (!view.root()) return word::stale;
    return open_document(view.image(), view.root(), story, part_uri, offset, token);
}

auto WordStoryPageCursor::open_document(const Document& doc, uint64_t root, Text story, Text part_uri,
                                        uint64_t offset, Cancel token) noexcept -> Expected<void> {
    using namespace word;
    if (impl_) return invalid;
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (!doc.packaged()) return stale;
    uint32_t scope{}, part_index{};
    bool has_index{};
    if (!parse_story_selector(story, scope, part_index, has_index)) return invalid;
    const auto* spec = story_spec(scope);
    if (!spec) return invalid;
    if (scope == kScopeBody && part_index != 0) return stale;

    auto& env = doc.env;
    SlabArena scratch(env.memory, Budget::staging, 4096);
    auto main_uri = main_part(doc, scratch);
    if (!main_uri) return std::unexpected(main_uri.error());
    Text target_uri = *main_uri;
    if (scope == kScopeBody) {
        if (!part_uri.empty() && normalize_part_uri(part_uri) != normalize_part_uri(*main_uri)) return stale;
    } else {
        Text dir, rels_path;
        if (auto r = word_dir_and_rels_uri(scratch, *main_uri, dir, rels_path); !r) return r;
        auto rels_blob = doc.part(rels_path, token);
        if (!rels_blob) return std::unexpected(rels_blob.error());
        if (auto r = resolve_story_from_rels(env, scratch, *main_uri, rels_blob->text(), spec->rel_kind,
                                             part_index, part_uri, target_uri, token); !r) return r;
    }

    auto blob = doc.part(target_uri, token);
    if (!blob) return std::unexpected(blob.error());
    auto raw = env.memory.allocate(Budget::staging, sizeof(Impl));
    if (!raw) return std::unexpected(raw.error());
    // Only the initial offset belongs to the projector. A page limit must
    // never filter away nested paragraphs queued behind an outer paragraph.
    WordStoryReaderConfig cfg{};
    cfg.part_index = part_index;
    cfg.offset = offset;
    impl_ = std::construct_at(static_cast<Impl*>(*raw), doc, root, *spec, cfg,
                              !part_uri.empty(), std::move(*blob));
    if (auto r = impl_->uri.append(target_uri.data(), target_uri.size()); !r) {
        close();
        return r;
    }
    impl_->proj.part_uri = Text(impl_->uri.data(), impl_->uri.size());
    auto init = impl_->proj.init_xml();
    if (!init) close();
    return init;
}

auto WordStoryPageCursor::next_page(uint32_t limit, WordStoryReadResult& out, Cancel token) noexcept
    -> Expected<void> {
    if (!impl_ || out.paragraphs.size()) return word::invalid;
    auto result = impl_->read(limit, out, token);
    if (!result) close();
    return result;
}

auto Document::read_word_story(Text story, Text part_uri, uint64_t offset, uint32_t limit,
                               WordStoryReadResult& out, Cancel token) const noexcept -> Expected<void> {
    WordStoryPageCursor cursor;
    if (auto r = cursor.open_document(*this, 0, story, part_uri, offset, token); !r) return r;
    return cursor.next_page(limit, out, token);
}

} // namespace ox
#endif // OPENXML_ENABLE_WORD
