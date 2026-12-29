#include "DeflateSession.hpp"
#include "PartWorkers.hpp"
#include "XmlText.hpp"

#include <bit>
#include <cstring>

namespace ox::opc {
namespace {
constexpr auto malformed = std::unexpected(InternalError::MalformedArchive);
constexpr auto limit = std::unexpected(InternalError::SecurityLimit);

inline auto hash_key(std::string_view key) noexcept -> uint64_t {
    uint64_t h = 0x9e3779b97f4a7c15ULL ^ (uint64_t(key.size()) * 0xbf58476d1ce4e5b9ULL);
    const char* p = key.data();
    std::size_t n = key.size();
    while (n >= 8) {
        uint64_t w;
        std::memcpy(&w, p, 8);
        h ^= w;
        h *= 0x94d049bb133111ebULL;
        h ^= h >> 31;
        p += 8;
        n -= 8;
    }
    if (n) {
        uint64_t w = 0;
        std::memcpy(&w, p, n);
        h ^= w;
        h *= 0x94d049bb133111ebULL;
        h ^= h >> 31;
    }
    return h;
}

auto normalize(Arena& scratch, std::string_view name) noexcept -> Expected<std::string_view> {
    if (name.empty() || name.size() > UINT16_MAX) return malformed;
    auto space = scratch.reserve(name.size());
    if (!space) return std::unexpected(space.error());
    return canonical(name, static_cast<char*>(*scratch.take(name.size(), 1)));
}

auto normalize_uri(EnvAllocator& memory, std::string_view uri, char (&stack)[512], Arena& spill) noexcept
    -> Expected<std::string_view> {
    if (uri.starts_with('/')) uri.remove_prefix(1);
    if (uri.empty() || uri.size() > UINT16_MAX) return malformed;
    if (uri.size() <= sizeof(stack)) return canonical(uri, stack);
    return normalize(spill, uri);
}
} // namespace

std::size_t Part::plain_size() const noexcept {
    if (const auto* raw = std::get_if<RawCompressed>(&content)) return raw->plain;
    if (const auto* b = std::get_if<RawBytes>(&content)) return b->bytes.bytes().size();
    if (const auto* d = std::get_if<L0CompactDom>(&content)) return d->xml.bytes().size();
    return std::get<L1DirectIR>(content).xml.bytes().size();
}

uint64_t Part::retained_bytes() const noexcept {
    uint64_t bytes = name.retained_bytes();
    bytes += key.retained_bytes();
    bytes += type.retained_bytes();
    bytes += baseline.retained_bytes();
    std::visit([&](const auto& value) noexcept {
        if constexpr (requires { value.frame; }) bytes += value.frame.retained_bytes();
        else if constexpr (requires { value.bytes; }) {
            bytes += value.bytes.retained_bytes();
            bytes += value.word_index.retained_bytes();
        } else {
            bytes += value.xml.retained_bytes();
            bytes += value.index.retained_bytes();
        }
    }, content);
    return bytes;
}

auto PartTable::rebuild_index(std::size_t skip_index, bool has_skip, std::size_t extra_slots) noexcept
    -> Expected<SharedPage<KeyIndex>> {
    const std::size_t count = (has_skip ? size_ - 1 : size_) + extra_slots;
    const std::size_t table_cap = count ? std::bit_ceil(std::max<std::size_t>(16, count * 2u)) : 0;
    SharedPage<KeyIndex> next;
    if (!table_cap) return next;
    auto idx = next.edit(*memory_, Budget::shared_baseline);
    if (!idx) return std::unexpected(idx.error());
    if (auto r = (*idx)->slots.reserve(table_cap); !r) return std::unexpected(r.error());
    auto ptr = (*idx)->slots.append_uninitialized(table_cap);
    if (!ptr) return std::unexpected(ptr.error());
    std::memset(*ptr, 0, table_cap * sizeof(std::uint32_t));
    const std::size_t mask = table_cap - 1u;
    std::uint32_t out_pos = 1u;
    for (std::size_t k = 0; k < size_; ++k) {
        if (has_skip && k == skip_index) continue;
        const auto key = (*this)[k].key.text();
        std::size_t pos = static_cast<std::size_t>(hash_key(key)) & mask;
        while ((*idx)->slots[pos]) pos = (pos + 1u) & mask;
        (*idx)->slots[pos] = out_pos++;
    }
    return next;
}

auto PartTable::fork(const PartTable& source) noexcept -> Expected<void> {
    if (pages_.size() || this == &source || memory_ != source.memory_)
        return std::unexpected(InternalError::InvalidArgument);
    if (auto r = pages_.reserve(source.pages_.size()); !r) return r;
    for (std::size_t i = 0; i < source.pages_.size(); ++i)
        if (auto r = pages_.push(source.pages_[i]); !r) return r;
    index_ = source.index_;
    size_ = source.size_;
    cache_reserve_ = source.cache_reserve_;
    return {};
}

auto PartTable::find_key(std::string_view key) const noexcept -> Expected<std::size_t> {
    const auto* idx = index_.get();
    if (!idx || idx->slots.size() == 0 || size_ == 0) return std::unexpected(InternalError::Stale);
    const std::size_t mask = idx->slots.size() - 1u;
    std::size_t pos = static_cast<std::size_t>(hash_key(key)) & mask;
    for (;;) {
        const std::uint32_t one_based = idx->slots[pos];
        if (!one_based) return std::unexpected(InternalError::Stale);
        const std::size_t slot = static_cast<std::size_t>(one_based - 1u);
        if ((*this)[slot].key.text() == key) return slot;
        pos = (pos + 1u) & mask;
    }
}

auto PartTable::reserve(std::size_t n) noexcept -> Expected<void> {
    if (auto r = pages_.reserve(n / width + (n % width != 0)); !r) return r;
    if (n > 0 && size_ == 0 && !index_.get()) {
        const std::size_t table_cap = std::bit_ceil(std::max<std::size_t>(16, n * 2u));
        auto idx = index_.edit(*memory_, Budget::shared_baseline);
        if (!idx) return std::unexpected(idx.error());
        if (auto r = (*idx)->slots.reserve(table_cap); !r) return std::unexpected(r.error());
        auto ptr = (*idx)->slots.append_uninitialized(table_cap);
        if (!ptr) return std::unexpected(ptr.error());
        std::memset(*ptr, 0, table_cap * sizeof(std::uint32_t));
    }
    return {};
}

auto PartTable::push(Part value) noexcept -> Expected<void> {
    const bool need_page = (size_ / width == pages_.size());
    if (need_page) {
        // Let Vec double the directory. A tight ledger may only have room
        // for the exact next page pointer, as in the old growth policy.
        if (!pages_.push({})) {
            if (auto r = pages_.reserve(pages_.size() + 1u); !r) return r;
            if (auto r = pages_.push({}); !r) return r;
        }
    }
    auto undo_page = [&]() noexcept {
        if (need_page) pages_.truncate(pages_.size() - 1u);
    };
    auto page = pages_[size_ / width].edit(*memory_, Budget::shared_baseline);
    if (!page) {
        undo_page();
        return std::unexpected(page.error());
    }
    const auto* cur_idx = index_.get();
    const bool need_rehash = !cur_idx || cur_idx->slots.size() == 0 || (size_ + 1u) * 2u > cur_idx->slots.size();
    auto insert_slot = [&](KeyIndex& kidx) noexcept {
        const std::size_t mask = kidx.slots.size() - 1u;
        std::size_t pos = static_cast<std::size_t>(hash_key(value.key.text())) & mask;
        while (kidx.slots[pos]) pos = (pos + 1u) & mask;
        kidx.slots[pos] = static_cast<std::uint32_t>(size_ + 1u);
    };
    if (need_rehash) {
        auto built = rebuild_index(0, false, 1);
        if (!built) {
            undo_page();
            return std::unexpected(built.error());
        }
        auto idx = built->edit(*memory_, Budget::shared_baseline);
        if (!idx) {
            undo_page();
            return std::unexpected(idx.error());
        }
        insert_slot(**idx);
        index_ = std::move(*built);
    } else if (index_.unique()) {
        // Exclusive index: update the slot in place without copying the table.
        auto idx = index_.edit(*memory_, Budget::shared_baseline);
        if (!idx) {
            undo_page();
            return std::unexpected(idx.error());
        }
        insert_slot(**idx);
    } else {
        SharedPage<KeyIndex> next_idx = index_;
        auto idx = next_idx.edit(*memory_, Budget::shared_baseline);
        if (!idx) {
            undo_page();
            return std::unexpected(idx.error());
        }
        insert_slot(**idx);
        index_ = std::move(next_idx);
    }
    (*page)->slots[size_ % width] = std::move(value);
    ++size_;
    return {};
}

auto PartTable::erase(std::size_t i) noexcept -> Expected<void> {
    if (i >= size_) return std::unexpected(InternalError::Stale);
    // Pre-build the new index and detach every affected page before shifting
    // any slot so an OOM leaves both pages_ and index_ completely intact.
    auto next_idx = rebuild_index(i, true, 0);
    if (!next_idx) return std::unexpected(next_idx.error());
    for (std::size_t p = i / width; p < pages_.size(); ++p) {
        if (auto page = pages_[p].edit(*memory_, Budget::shared_baseline); !page)
            return std::unexpected(page.error());
    }
    for (std::size_t k = i + 1; k < size_; ++k) {
        auto dst = pages_[(k - 1) / width].edit(*memory_, Budget::shared_baseline);
        auto src = pages_[k / width].edit(*memory_, Budget::shared_baseline);
        (*dst)->slots[(k - 1) % width] = std::move((*src)->slots[k % width]);
    }
    const std::size_t last = size_ - 1;
    auto tail = pages_[last / width].edit(*memory_, Budget::shared_baseline);
    (*tail)->slots[last % width] = {};
    --size_;
    const std::size_t needed_pages = size_ / width + (size_ % width != 0);
    if (pages_.size() > needed_pages) pages_.truncate(needed_pages);
    index_ = std::move(*next_idx);
    return {};
}

auto PartTable::edit(std::size_t i) noexcept -> Expected<Part*> {
    if (i >= size_) return std::unexpected(InternalError::Stale);
    auto page = pages_[i / width].edit(*memory_);
    if (!page) return std::unexpected(page.error());
    return &(*page)->slots[i % width];
}

auto Parts::find(std::string_view uri) const noexcept -> Expected<std::size_t> {
    char stack[512];
    Arena spill(store.memory, Budget::staging);
    auto key = normalize_uri(store.memory, uri, stack, spill);
    if (!key) return std::unexpected(key.error());
    return items.find_key(*key);
}

auto Parts::add_baseline(std::string_view name, Blob type, Content content) noexcept -> Expected<void> {
    if (items.size() >= Limits{}.max_parts) return limit;
    char stack[512];
    Arena spill(store.memory, Budget::staging);
    auto key = normalize_uri(store.memory, name, stack, spill);
    if (!key) return std::unexpected(key.error());
    if (items.find_key(*key)) return malformed;
    auto k = store.copy(*key);
    if (!k) return std::unexpected(k.error());
    auto n = store.copy(name);
    if (!n) return std::unexpected(n.error());
    return items.push({*n, *k, std::move(type), std::move(content)});
}

auto Parts::add_new(std::string_view name, Blob type, Content content) noexcept -> Expected<void> {
    if (items.size() >= Limits{}.max_parts) return limit;
    char stack[512];
    Arena spill(store.memory, Budget::staging);
    auto key = normalize_uri(store.memory, name, stack, spill);
    if (!key) return std::unexpected(key.error());
    if (items.find_key(*key)) return malformed;
    auto k = store.copy(*key);
    if (!k) return std::unexpected(k.error());
    auto n = store.copy(name);
    if (!n) return std::unexpected(n.error());
    return items.push({*n, *k, std::move(type), std::move(content), 1u});
}

auto Parts::add(std::string_view name, Blob type, Content content) noexcept -> Expected<void> {
    return add_new(name, std::move(type), std::move(content));
}

auto Parts::remove(std::size_t i) noexcept -> Expected<void> {
    return items.erase(i);
}

// The immutable source is the sole backing for the index. Compact nodes
// refer to their parent, while the direct representation stores a flat range
// per top-level child, avoiding a second tree for hot parts.
auto Parts::promote(std::size_t i, bool direct, Cancel cancel) noexcept -> Expected<void> {
    if (i >= items.size()) return std::unexpected(InternalError::Stale);
    auto bytes = items[i].materialize(store, cancel);
    if (!bytes) return std::unexpected(bytes.error());
    struct Range { uint32_t offset, length, parent; };
    Vec<Range> ranges(store.memory, Budget::staging);
    uint32_t parents[256]{};
    XmlPull pull;
    if (auto r = pull.open(store.memory, bytes->text()); !r) return r;
    for (;;) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Event::Kind::Finished) break;
        if (e->kind == Event::Kind::Text || (direct && e->depth > 2)) continue;
        auto pos = static_cast<uint32_t>(e->bytes.data() - bytes->text().data());
        if (e->kind == Event::Kind::Start) {
            parents[e->depth-1] = static_cast<uint32_t>(ranges.size());
            if (auto r = ranges.push({pos, 0, e->depth > 1 ? parents[e->depth-2] : UINT32_MAX}); !r) return r;
        } else {
            auto& range = ranges[parents[e->depth-1]];
            range.length = static_cast<uint32_t>(pos + e->bytes.size() - range.offset);
        }
    }
    auto index = store.intern(std::as_bytes(std::span(ranges.data(), ranges.size())), Budget::private_chunks);
    if (!index) return std::unexpected(index.error());
    if (direct) return replace(i, L1DirectIR{*bytes, *index}, cancel);
    return replace(i, L0CompactDom{*bytes, *index}, cancel);
}

auto Parts::install(std::size_t i, Content next, Blob baseline, bool has_baseline, Cancel cancel,
                    uint64_t edits, const Blob* original_plain) noexcept -> Expected<void> {
    if (!edits || i >= items.size() || items[i].generation > UINT64_MAX - edits)
        return std::unexpected(InternalError::Stale);
    if (!has_baseline && items[i].deferred) {
        if (original_plain && *original_plain && items[i].generation == 0 &&
            xml_type(items[i].type.text()) &&
            original_plain->bytes().size() == items[i].plain_size()) {
            if (auto r = inspect_xml_baseline(store, items[i].key.text(), original_plain->text(),
                                              cancel, baseline); !r) return r;
            has_baseline = true;
        } else {
            auto captured = original_baseline(items[i], store, cancel);
            if (!captured) return std::unexpected(captured.error());
            baseline = std::move(*captured);
            has_baseline = true;
        }
    }
    static_assert(std::is_nothrow_move_assignable_v<Content>);
    auto slot = items.edit(i);
    if (!slot) return std::unexpected(slot.error());
    (*slot)->content = std::move(next);
    if (has_baseline) (*slot)->baseline = std::move(baseline);
    (*slot)->deferred = false;
    (*slot)->generation += edits;
    return {};
}

auto Parts::replace(std::size_t i, Content next, Cancel cancel, uint64_t edits,
                    const Blob* original_plain) noexcept -> Expected<void> {
    return install(i, std::move(next), {}, false, cancel, edits, original_plain);
}

auto Parts::replace_xml(std::size_t i, Blob xml, Cancel cancel, uint64_t edits,
                        const Blob* original_plain) noexcept -> Expected<void> {
    if (!edits || i >= items.size() || items[i].generation > UINT64_MAX - edits)
        return std::unexpected(InternalError::Stale);
    const bool need_baseline = items[i].deferred;
    const auto key = items[i].key.text();
    Blob baseline{};
    bool clean = false;
    auto run_syntax = [&]() noexcept -> Expected<void> {
        return inspect_xml_clean(store.memory, key, xml.text(), cancel, clean);
    };
    const bool reuse_plain = need_baseline && original_plain && *original_plain &&
        items[i].generation == 0 && xml_type(items[i].type.text()) &&
        original_plain->bytes().size() == items[i].plain_size();
    auto run_base = [&]() noexcept -> Expected<void> {
        if (reuse_plain) {
            return inspect_xml_baseline(store, key, original_plain->text(), cancel, baseline);
        }
        auto b = original_baseline(items[i], store, cancel);
        if (!b) return std::unexpected(b.error());
        baseline = std::move(*b);
        return {};
    };
    if (need_baseline) {
        const std::size_t work = items[i].plain_size() + xml.bytes().size();
        const std::size_t per_lane = reuse_plain ? 65536u : (items[i].plain_size() / 2u + 65536u);
        const auto lanes = part_workers(store.memory, Budget::decompress, per_lane, 2, work);
        auto r = run_part_jobs(2, lanes, cancel, [&](auto next) noexcept -> Expected<void> {
            for (auto j = next(); j < 2; j = next()) {
                auto jr = (j == 0) ? run_syntax() : run_base();
                if (!jr) return jr;
            }
            return {};
        });
        if (!r && r.error() == InternalError::BudgetExceeded && lanes > 1) {
            r = run_syntax();
            if (r) r = run_base();
        }
        if (!r) return r;
    } else {
        if (auto r = run_syntax(); !r) return r;
    }
    return install(i, RawBytes{std::move(xml), false, clean}, std::move(baseline), need_baseline, cancel, edits);
}

auto Parts::plan_zip(ZipPlan& plan, Cancel cancel) const noexcept -> Expected<void> {
    if (!items.size() || items.size() > Limits{}.max_parts) return malformed;
    plan.entries.clear();
    plan.local = 0;
    plan.central = 0;
    if (auto r = plan.entries.reserve(items.size()); !r) return std::unexpected(r.error());

    struct DirtyJob {
        std::size_t entry_idx;
        Blob plain;
        unsigned crc{};
    };
    Vec<DirtyJob> dirty(store.memory, Budget::staging);
    uint64_t total_plain = 0;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& part = items[i];
        ZipPlan::Entry e{};
        e.name = part.name;
        if (auto raw = std::get_if<RawCompressed>(&part.content)) {
            e.frame = *raw; // Neither inflate nor deflate unchanged frames.
            total_plain += raw->plain;
            if (auto r = plan.entries.push(std::move(e)); !r) return std::unexpected(r.error());
            continue;
        }
        auto plain = part.materialize(store, cancel);
        if (!plain) return std::unexpected(plain.error());
        auto bytes = plain->bytes();
        if (bytes.size() > Limits{}.max_part_bytes) return limit;
        const auto size = static_cast<unsigned>(bytes.size());
        const auto crc = crc32_ieee(bytes.data(), size);
        total_plain += size;
        e.frame = {*plain, size, crc, 0};
        if (auto r = plan.entries.push(std::move(e)); !r) return std::unexpected(r.error());
        if (size >= 512u && xml_type(part.type.text())) {
            if (auto r = dirty.push({i, std::move(*plain), crc}); !r) return std::unexpected(r.error());
        }
    }
    if (total_plain > Limits{}.max_total_bytes) return limit;

    constexpr std::size_t kChunkThreshold = 4u << 20;
    constexpr std::size_t kChunkSize = 1u << 20;
    auto compress_chunked = [&](const DirtyJob& job) noexcept -> Expected<void> {
        const auto bytes = job.plain.bytes();
        const std::size_t n_chunks = (bytes.size() + kChunkSize - 1u) / kChunkSize;
        Vec<Blob> chunks(store.memory, Budget::staging);
        if (auto r = chunks.reserve(n_chunks); !r) return std::unexpected(r.error());
        for (std::size_t c = 0; c < n_chunks; ++c) {
            if (auto r = chunks.push({}); !r) return std::unexpected(r.error());
        }
        auto run_chunks = [&](unsigned lanes) noexcept -> Expected<void> {
            return run_part_jobs(n_chunks, lanes, cancel, [&](auto next) noexcept -> Expected<void> {
                DeflateSession session;
                Vec<std::byte> buf(store.memory, Budget::staging);
                for (auto c = next(); c < n_chunks; c = next()) {
                    const std::size_t off = c * kChunkSize;
                    const std::size_t len = std::min(kChunkSize, bytes.size() - off);
                    const bool is_last = (c + 1u == n_chunks);
                    if (auto r = session.compress(store.memory, bytes.subspan(off, len), buf, cancel, is_last); !r)
                        return r;
                    auto b = store.copy_unindexed(Bytes(buf.data(), buf.size()), Budget::staging);
                    if (!b) return std::unexpected(b.error());
                    chunks[c] = std::move(*b);
                }
                return {};
            });
        };
        const auto lanes = part_workers(store.memory, Budget::staging, kChunkSize + (256u << 10), n_chunks, bytes.size());
        auto cr = run_chunks(lanes);
        if (!cr && cr.error() == InternalError::BudgetExceeded && lanes > 1) {
            cr = run_chunks(1);
        }
        if (!cr) return cr;
        std::size_t total_comp = 0;
        for (std::size_t c = 0; c < n_chunks; ++c) total_comp += chunks[c].bytes().size();
        const auto size = static_cast<unsigned>(bytes.size());
        if (total_comp > 0 && total_comp < size &&
            std::uint64_t(size) <= std::uint64_t(total_comp) * Limits{}.max_ratio) {
            auto packed = store.assemble_unindexed(total_comp, [&](std::byte* dst) noexcept -> Expected<void> {
                for (std::size_t c = 0; c < n_chunks; ++c) {
                    const auto cb = chunks[c].bytes();
                    if (!cb.empty()) {
                        std::memcpy(dst, cb.data(), cb.size());
                        dst += cb.size();
                    }
                }
                return {};
            }, Budget::staging);
            if (!packed) return std::unexpected(packed.error());
            plan.entries[job.entry_idx].frame = {std::move(*packed), size, job.crc, 8};
        }
        return {};
    };

    if (dirty.size() == 1) {
        if (dirty[0].plain.bytes().size() >= kChunkThreshold) {
            if (auto r = compress_chunked(dirty[0]); !r) return r;
        } else {
            DeflateSession session;
            Vec<std::byte> buf(store.memory, Budget::staging);
            const auto bytes = dirty[0].plain.bytes();
            if (auto r = session.compress(store.memory, bytes, buf, cancel, true); !r) return r;
            const auto size = static_cast<unsigned>(bytes.size());
            if (buf.size() > 0 && buf.size() < size &&
                std::uint64_t(size) <= std::uint64_t(buf.size()) * Limits{}.max_ratio) {
                auto packed = store.copy_unindexed(Bytes(buf.data(), buf.size()), Budget::staging);
                if (!packed) return std::unexpected(packed.error());
                plan.entries[dirty[0].entry_idx].frame = {std::move(*packed), size, dirty[0].crc, 8};
            }
        }
    } else if (dirty.size() > 1) {
        Vec<std::size_t> small_jobs(store.memory, Budget::staging);
        uint64_t small_bytes = 0;
        for (std::size_t j = 0; j < dirty.size(); ++j) {
            if (dirty[j].plain.bytes().size() >= kChunkThreshold) {
                if (auto r = compress_chunked(dirty[j]); !r) return r;
            } else {
                if (auto r = small_jobs.push(j); !r) return std::unexpected(r.error());
                small_bytes += dirty[j].plain.bytes().size();
            }
        }
        if (small_jobs.size()) {
            std::size_t max_small = 0;
            for (std::size_t k = 0; k < small_jobs.size(); ++k)
                max_small = std::max(max_small, dirty[small_jobs[k]].plain.bytes().size());
            auto run_small = [&](unsigned lanes) noexcept -> Expected<void> {
                return run_part_jobs(small_jobs.size(), lanes, cancel, [&](auto next) noexcept -> Expected<void> {
                    DeflateSession session;
                    Vec<std::byte> buf(store.memory, Budget::staging);
                    for (auto k = next(); k < small_jobs.size(); k = next()) {
                        const auto& job = dirty[small_jobs[k]];
                        const auto bytes = job.plain.bytes();
                        if (auto r = session.compress(store.memory, bytes, buf, cancel, true); !r) return r;
                        const auto size = static_cast<unsigned>(bytes.size());
                        if (buf.size() > 0 && buf.size() < size &&
                            std::uint64_t(size) <= std::uint64_t(buf.size()) * Limits{}.max_ratio) {
                            auto packed = store.copy_unindexed(Bytes(buf.data(), buf.size()), Budget::staging);
                            if (!packed) return std::unexpected(packed.error());
                            plan.entries[job.entry_idx].frame = {std::move(*packed), size, job.crc, 8};
                        }
                    }
                    return {};
                });
            };
            const auto lanes = part_workers(store.memory, Budget::staging, max_small + (256u << 10),
                                            small_jobs.size(), small_bytes);
            auto sr = run_small(lanes);
            if (!sr && sr.error() == InternalError::BudgetExceeded && lanes > 1) {
                sr = run_small(1);
            }
            if (!sr) return sr;
        }
    }

    for (std::size_t i = 0; i < plan.entries.size(); ++i) {
        auto& e = plan.entries[i];
        e.offset = static_cast<unsigned>(plan.local);
        plan.local += 30ull + e.name.bytes().size() + e.frame.frame.bytes().size();
        plan.central += 46ull + e.name.bytes().size();
        if (plan.size() > UINT32_MAX) return limit;
    }
    return {};
}

auto ZipPlan::emit(void* context, Sink write, Cancel cancel) const noexcept -> Expected<void> {
    constexpr auto failed = std::unexpected(InternalError::InvalidArgument);
    std::byte header[46];
    auto* cursor = header;
    auto put = [&](uint64_t value, unsigned n = 2) noexcept {
        for (unsigned i = 0; i < n; ++i) *cursor++ = std::byte((value >> (8*i)) & 255);
    };
    for (bool directory : {false, true}) {
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (cancel.requested()) return cancelled;
            const auto& e = entries[i];
            auto data = e.frame.frame.bytes();
            cursor = header;
            put(directory ? 0x02014b50 : 0x04034b50, 4);
            if (directory) put(20);
            put(20); put(0x800); put(e.frame.method); put(0); put(33);
            put(e.frame.crc, 4); put(data.size(), 4); put(e.frame.plain, 4);
            put(e.name.bytes().size()); put(0);
            if (directory) { put(0); put(0); put(0); put(0, 4); put(e.offset, 4); }
            if (!write(context, Bytes(header, cursor)) || !write(context, e.name.bytes())) return failed;
            if (!directory && !data.empty() && !write(context, data)) return failed;
        }
    }
    cursor = header;
    put(0x06054b50, 4); put(0, 4); put(entries.size()); put(entries.size());
    put(central, 4); put(local, 4); put(0);
    if (!write(context, Bytes(header, cursor))) return failed;
    return {};
}

auto Parts::save_zip(Cancel cancel) const noexcept -> Expected<Blob> {
    ZipPlan plan(store.memory);
    if (auto r = plan_zip(plan, cancel); !r) return std::unexpected(r.error());
    return store.assemble_unindexed(static_cast<std::size_t>(plan.size()), [&](std::byte* dst) noexcept {
        return plan.emit(&dst, [](void* ctx, Bytes data) noexcept {
            auto& out = *static_cast<std::byte**>(ctx);
            std::memcpy(out, data.data(), data.size());
            out += data.size();
            return true;
        }, cancel);
    });
}
} // namespace ox::opc
