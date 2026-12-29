#include "ox/Engine.hpp"
#include "ox/Package.hpp"
#include "ox/Pattern.hpp"
#include "../../engine/l1_domain/RelationshipIndex.hpp"
#include "openxml/core/ElementFactory.hpp"
#include "openxml/core/OpenXmlCompositeElement.hpp"
#include "openxml/core/OpenXmlUnknownElement.hpp"
#include "openxml/core/XmlReader.hpp"
#include <array>
#include <atomic>
#include <cstdio>
#include <chrono>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>
#include <zlib.h>
#if !defined(__wasm__)
#include "Concurrency.hpp"
#endif

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (0)

using namespace ox;

int test_transactions();
int test_limits_and_schema();
#if OPENXML_ENABLE_WORD
int test_word_projection();
#endif

#ifdef OPENXML_INFLATE_PROBES
#include "../../engine/l0_opc/InflateProbe.hpp"
#include <semaphore>

static int joined_cold_read() {
    Limits limits;
    limits.fill(4u << 20);
    EnvAllocator memory(limits);
    {
        BlobStore store(memory);
        std::string text(1u << 18, 'x');
        std::vector<Bytef> packed(compressBound(text.size()));
        z_stream z{};
        REQUIRE(deflateInit2(&z, 1, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) == Z_OK);
        z.next_in = reinterpret_cast<Bytef*>(text.data());
        z.avail_in = static_cast<uInt>(text.size());
        z.next_out = packed.data();
        z.avail_out = static_cast<uInt>(packed.size());
        REQUIRE(deflate(&z, Z_FINISH) == Z_STREAM_END);
        REQUIRE(deflateEnd(&z) == Z_OK);
        auto frame = store.intern(std::as_bytes(std::span(packed.data(), z.total_out)));
        auto mem = memory.allocate(Budget::shared_baseline, sizeof(opc::InflateCache));
        REQUIRE(mem && frame);
        opc::InflateCacheRef ref(std::construct_at(static_cast<opc::InflateCache*>(*mem), memory, 1u << 20));
        auto crc = static_cast<unsigned>(crc32(0, reinterpret_cast<const Bytef*>(text.data()), static_cast<uInt>(text.size())));
        opc::Part part{};
        part.content = opc::RawCompressed{*frame, static_cast<unsigned>(text.size()), crc, 8, ref, 1};

        for (unsigned round = 0; round < 12; ++round) {
            ref.get()->ordinal = 0;
            ref.get()->plain = {};
            const bool cancel_first = round % 2 == 0;
            struct Sync {
                std::binary_semaphore paused{0}, resume{0}, cancelled{0};
                bool timed_out{};
                std::atomic_uint joined{}, producers{};
            } sync;
            std::atomic_bool stop_first{}, stop_waiter{};
            std::array<Expected<Blob>, 8> results;
            std::vector<std::thread> workers;
            auto read = [&](unsigned i) {
                opc::probe::context = &sync;
                opc::probe::joined = &sync.joined;
                opc::probe::after_claim = [](void* ctx) noexcept {
                    auto& state = *static_cast<Sync*>(ctx);
                    if (++state.producers == 1) {
                        state.paused.release();
                        state.timed_out = !state.resume.try_acquire_for(std::chrono::seconds(20));
                    }
                };
                Cancel cancel{i == 0 ? &stop_first : i == 1 ? &stop_waiter : nullptr};
                results[i] = part.materialize(store, cancel);
                if (i == 1) sync.cancelled.release();
            };
            workers.emplace_back(read, 0);
            if (!sync.paused.try_acquire_for(std::chrono::seconds(5))) {
                sync.resume.release();
                workers[0].join();
                REQUIRE(false && "cold read did not start a producer");
            }
            for (unsigned i = 1; i < results.size(); ++i) workers.emplace_back(read, i);
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
            while (sync.joined != results.size() - 1 && std::chrono::steady_clock::now() < deadline)
                std::this_thread::yield();
            const bool all_joined = sync.joined == results.size() - 1;
            stop_waiter = true;
            // A cancelled waiter must return before the producer resumes.
            const bool independent = sync.cancelled.try_acquire_for(std::chrono::seconds(5));
            stop_first = cancel_first;
            sync.resume.release();
            for (auto& worker : workers) worker.join();
            REQUIRE(independent && !sync.timed_out && all_joined);
            REQUIRE(sync.producers == (cancel_first ? 2u : 1u));
            for (unsigned i = 0; i < results.size(); ++i) {
                if (i == 1 || (!i && cancel_first))
                    REQUIRE(!results[i] && results[i].error() == InternalError::Cancelled);
                else
                    REQUIRE(results[i] && results[i]->text() == text &&
                            results[i]->bytes().data() == ref.get()->plain.bytes().data());
            }
            REQUIRE(!ref.get()->flights && !memory.used(Budget::decompress));
        }
    }
    for (unsigned i = 0; i < budget_count; ++i) REQUIRE(!memory.used(Budget(i)));
    return 0;
}
#endif

static int relationship_lookup() {
    Limits limits{};
    limits.fill(1u << 20);
    EnvAllocator memory(limits);
    struct Rel { Text id; unsigned target; };
    Vec<Rel> rows(memory, Budget::staging);
    REQUIRE(rows.push({"rId11", 1}) && rows.push({"rId1", 2}));
    auto check = [&](bool expect_index) {
        const auto count = memory.allocations();
        const RelationshipIndex index(memory, rows);
        return (memory.allocations() > count) == expect_index &&
               index.find("rId1") == &rows[1] && index.find("rId11") == &rows[0] &&
               !index.find("rid1") && !index.find("rId");
    };
    REQUIRE(check(false));
    std::vector<std::string> names;
    names.reserve(512);
    for (unsigned i = 512; i > 0; --i) {
        names.push_back("rId" + std::to_string(i));
        REQUIRE(rows.push({names.back(), i}));
    }
    REQUIRE(check(true));
    const auto remaining = memory.limit(Budget::staging) - memory.used(Budget::staging);
    REQUIRE(memory.charge(Budget::staging, remaining));
    REQUIRE(check(false));
    memory.refund(Budget::staging, remaining);
    return 0;
}

static int optional_cell_index() {
    Limits limits{};
    limits.fill(4096);
    EnvAllocator memory(limits);
    const auto budget = Budget::staging;
    {
        RowIndex index(memory);
        auto sync = [&](unsigned count) {
            return index.sync(count, [](uint32_t i) { return i; },
                              [](uint32_t i, uint32_t j) { return i == j; });
        };
        auto check = [&](unsigned count) {
            for (unsigned i = 0; i <= count; ++i)
                if (index.find_or_scan(count, i, [i](std::size_t j) { return j == i; }) != i)
                    return false;
            return true;
        };
        // Permit 64 slots, but not a full table for the loaded cells.
        REQUIRE(memory.charge(budget, 4096 - 256));
        REQUIRE(!sync(100) && !sync(101) && check(101));
        memory.refund(budget, 4096 - 256);
        REQUIRE(sync(101) && check(101));
        const auto remaining = memory.limit(budget) - memory.used(budget);
        REQUIRE(memory.charge(budget, remaining));
        REQUIRE(!sync(129) && check(129)); // old index must not hide the appended keys
        memory.refund(budget, remaining);
        REQUIRE(sync(129) && check(129));
    }
    REQUIRE(memory.used(budget) == 0);
    return 0;
}

static int incremental_pages() {
    Limits limits{};
    limits.fill(8u << 20);
    EnvAllocator memory(limits);
    BlobStore store(memory);
    constexpr unsigned count = 2048;
    for (bool reserve : {false, true}) {
        opc::PartTable table(memory);
        if (reserve) REQUIRE(table.reserve(count));
        const auto start = memory.allocations();
        for (unsigned i = 0; i < count; ++i) {
            auto key = store.copy("p" + std::to_string(i), Budget::private_chunks);
            REQUIRE(key && table.push({*key, *key, {}, opc::RawBytes{}}));
        }
        // One blob per row and one page per 32 rows, plus at most seven directory
        // allocations and nine pairs of index allocations without reserve.
        auto overhead = memory.allocations() - start - count;
        REQUIRE(reserve ? overhead == 64 : overhead <= 64 + 7 + 2 * 9);
        REQUIRE(table.find_key("p2047").value_or(0) == 2047);
    }
    const auto account = Budget::shared_baseline;
    {
        opc::Parts parts(store);
        REQUIRE(parts.items.reserve(64));
        for (int i = 0; i < 32; ++i)
            REQUIRE(parts.add_new("p" + std::to_string(i), {}, opc::RawBytes{}));
        const auto remaining = memory.limit(account) - memory.used(account);
        REQUIRE(memory.charge(account, remaining));
        // Pre-existing key and reserved directory leave only the new page to allocate.
        auto failed = parts.items.push({{}, parts.items[0].key, {}, opc::RawBytes{}});
        REQUIRE(!failed && failed.error() == InternalError::BudgetExceeded);
        REQUIRE(parts.items.size() == 32 && memory.used(account) == memory.limit(account));
        memory.refund(account, remaining);
        REQUIRE(parts.add_new("p32", {}, opc::RawBytes{}));
        REQUIRE(parts.items.find_key("p32").value_or(0) == 32);
    }
    for (unsigned i = 0; i < budget_count; ++i) REQUIRE(memory.used(Budget(i)) == 0);
    return 0;
}

static int shared_part_pages(EnvAllocator& memory, BlobStore& store) {
    opc::Parts source(store), draft(store);
    auto old = store.copy("<old/>"), next = store.copy("<next/>");
    REQUIRE(old && next);
    for (unsigned i = 0; i < 67; ++i)
        REQUIRE(source.add_baseline("part" + std::to_string(i) + ".xml", {}, opc::RawBytes{*old}));
    REQUIRE(draft.items.fork(source.items));
    for (unsigned i = 0; i < 67; ++i) REQUIRE(&draft.items[i] == &source.items[i]);
    const auto budget = Budget::private_chunks;
    auto hold = memory.limit(budget) - memory.used(budget);
    REQUIRE(memory.charge(budget, hold));
    auto denied = draft.replace(32, opc::RawBytes{*next});
    REQUIRE(!denied && denied.error() == InternalError::BudgetExceeded);
    REQUIRE(&draft.items[32] == &source.items[32] && !source.items[32].generation);
    memory.refund(budget, hold);
    REQUIRE(draft.replace(32, opc::RawBytes{*next}));
    REQUIRE(draft.items[32].generation == 1 && source.items[32].generation == 0);
    REQUIRE(&draft.items[31] == &source.items[31] && &draft.items[64] == &source.items[64]);
    REQUIRE(&draft.items[32] != &source.items[32] && &draft.items[63] != &source.items[63]);
    const auto allocations = memory.allocations();
    REQUIRE(draft.replace(63, opc::RawBytes{*next}) && memory.allocations() == allocations);
    REQUIRE(source.items[32].materialize(store)->text() == "<old/>");
    REQUIRE(draft.items[32].materialize(store)->text() == "<next/>");
    REQUIRE(draft.find("/%50ART32.Xml") == 32 && source.find("Part32.xml") == 32);
    REQUIRE(memory.allocations() == allocations);
    for (auto bad : {"../part32.xml", "%2E%2e/part32.xml", "%2fpart32.xml", "x\\a", "//part32.xml"}) {
        auto index = draft.find(bad);
        REQUIRE(!index && index.error() == InternalError::MalformedArchive);
    }
    const auto shared = Budget::shared_baseline;
    hold = memory.limit(shared) - memory.used(shared);
    REQUIRE(memory.charge(shared, hold));
    auto failed = draft.remove(31);
    REQUIRE(!failed && failed.error() == InternalError::BudgetExceeded);
    REQUIRE(draft.find("part32.xml") == 32 && source.find("part32.xml") == 32);
    memory.refund(shared, hold);
    REQUIRE(draft.remove(31));
    REQUIRE(!draft.find("part31.xml") && draft.find("part32.xml") == 31 && draft.find("part66.xml") == 65);
    REQUIRE(draft.add("Part31.xml", {}, opc::RawBytes{*next}));
    REQUIRE(draft.items[66].generation == 1);
    REQUIRE(draft.find("part31.xml") == 66 && source.find("part31.xml") == 31);
    auto duplicate = draft.add("%50ART31.xml", {}, opc::RawBytes{*old});
    REQUIRE(!duplicate && duplicate.error() == InternalError::MalformedArchive);
    REQUIRE(source.find("part66.xml") == 66 && source.items[31].materialize(store)->text() == "<old/>");
    return 0;
}

#if !defined(__wasm__)
static int lost_replace_receipt() {
    using enum FileOutcome;
    namespace fs = std::filesystem;
    const auto path = "publish-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".tmp";
    const std::string_view old = "before", next = "after", other = "external";
    auto bytes = [](std::string_view v) { return std::as_bytes(std::span(v)); };
    // NIST million-'a' vector exercises both bulk and padded SHA-256 blocks.
    auto digest = opc::digest(bytes(std::string(1000000, 'a')));
    REQUIRE(std::string_view(digest.data(), digest.size()) ==
            "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    auto original = opc::digest(bytes(old)), wanted = opc::digest(bytes(next));
    std::string_view prior(original.data(), original.size());
    REQUIRE(opc::replace_file(path, {}, bytes(old), original) == Published);
    REQUIRE(opc::reconcile_file(path, prior, wanted) == Failed);
    // Discard the actual receipt. The only evidence available is the file.
    (void)opc::replace_file(path, prior, bytes(next), wanted);
    REQUIRE(opc::reconcile_file(path, prior, wanted) == Published);
    REQUIRE(opc::replace_file(path, {wanted.data(), wanted.size()}, bytes(other), opc::digest(bytes(other))) == Published);
    REQUIRE(opc::reconcile_file(path, prior, wanted) == Uncertain);
    std::error_code ec;
    REQUIRE(fs::remove(path, ec) && !ec);
    REQUIRE(opc::reconcile_file(path, prior, wanted) == Uncertain);
    return 0;
}
#endif

static int cached_pull_events(EnvAllocator& memory) {
    using Kind = opc::Event::Kind;
    constexpr auto xml =
        "<r xmlns='base' xmlns:p='outer'><p:a/><p:a id='7' x=\"abc\">text</p:a>"
        "<p:a id='8'><p:q xmlns:p='inner'><p:a/></p:q></p:a>"
        "<p:a id='a&amp;b' x='1\t2\r\n3' p:id='alias'></p:a>"
        "<a><q></q></a><a xmlns=''><a></a></a><a></a></r>";
    std::atomic_bool cancelled{};
    opc::Limits limits{};
    limits.cancel.flag = &cancelled;
    opc::XmlPull reader;
    REQUIRE(reader.open(memory, xml, limits));
    const auto allocations = memory.allocations();
    auto matches = [&](Kind kind, std::string_view name, std::string_view bytes, unsigned depth) {
        auto e = reader.next();
        return e && e->kind == kind && e->name == name && e->bytes == bytes &&
               e->depth == depth && e->attributes.empty();
    };
    REQUIRE(matches(Kind::Start, "base\x1fr", "<r xmlns='base' xmlns:p='outer'>", 1));
    REQUIRE(matches(Kind::Start, "outer\x1f" "a", "<p:a/>", 2));
    REQUIRE(matches(Kind::End, "outer\x1f" "a", "", 2));
    cancelled = true;
    auto stopped = reader.next();
    REQUIRE(!stopped && stopped.error() == InternalError::Cancelled);
    cancelled = false;
    auto row = reader.next();
    REQUIRE(row && row->kind == Kind::Start && row->depth == 2 && row->name == "outer\x1f" "a");
    REQUIRE(row->bytes == "<p:a id='7' x=\"abc\">" && row->attributes.size() == 2);
    REQUIRE(row->attr("id") == "7" && row->attr("x") == "abc");
    REQUIRE(matches(Kind::Text, "", "text", 2) && !reader.opaque(*row));
    REQUIRE(matches(Kind::End, "outer\x1f" "a", "</p:a>", 2));
    auto next = reader.next();
    REQUIRE(next && next->attr("id") == "8");
    auto captured = reader.opaque(*next);
    REQUIRE(captured && captured->bytes == "<p:a id='8'><p:q xmlns:p='inner'><p:a/></p:q></p:a>");
    REQUIRE(!reader.opaque(*next));
    auto decoded = reader.next();
    REQUIRE(decoded && decoded->ns() == "outer" && decoded->attr("id") == "a&b");
    REQUIRE(decoded->attr("x") == "1 2 3" && decoded->attr("outer\x1fid") == "alias");
    REQUIRE(matches(Kind::End, "outer\x1f" "a", "</p:a>", 2));
    // 'a' and 'q' map to the same cache slot. A child's spelling must
    // never become its parent's end name, even after a scope change.
    REQUIRE(matches(Kind::Start, "base\x1f" "a", "<a>", 2));
    REQUIRE(matches(Kind::Start, "base\x1fq", "<q>", 3));
    REQUIRE(matches(Kind::End, "base\x1fq", "</q>", 3));
    REQUIRE(matches(Kind::End, "base\x1f" "a", "</a>", 2));
    REQUIRE(matches(Kind::Start, "a", "<a xmlns=''>", 2));
    REQUIRE(matches(Kind::Start, "a", "<a>", 3));
    REQUIRE(matches(Kind::End, "a", "</a>", 3));
    REQUIRE(matches(Kind::End, "a", "</a>", 2));
    REQUIRE(matches(Kind::Start, "base\x1f" "a", "<a>", 2));
    REQUIRE(matches(Kind::End, "base\x1f" "a", "</a>", 2));
    REQUIRE(matches(Kind::End, "base\x1fr", "</r>", 1));
    REQUIRE(matches(Kind::Finished, "", "", 0) && memory.allocations() == allocations);
    return 0;
}

static int pull_namespaces(EnvAllocator& memory) {
    using Kind = opc::Event::Kind;
    // A default namespace never qualifies unprefixed attributes. A self-closing
    // element must retain its own bindings until its synthetic End is emitted.
    constexpr auto xml = "<sheet xmlns='urn:one' xmlns:p='urn:outer'><row r='7'>"
                         "<p:c xmlns:p='urn:inner' p:id='42' r='A7'/><p:c/>"
                         "<row xmlns=''><c/></row><c/></row></sheet>";
    opc::XmlPull reader;
    REQUIRE(reader.open(memory, xml));
    const auto allocations = memory.allocations();
    auto matches = [&](Kind kind, std::string_view ns, std::string_view local, unsigned depth) {
        auto e = reader.next();
        return e && e->kind == kind && e->ns() == ns && e->local() == local && e->depth == depth;
    };
    REQUIRE(matches(Kind::Start, "urn:one", "sheet", 1));
    auto row = reader.next();
    REQUIRE(row && row->attr("r") == "7" && row->name == "urn:one\x1frow" && row->attributes.size() == 1);
    auto cell = reader.next();
    REQUIRE(cell && cell->name == "urn:inner\x1f" "c" && cell->attributes.size() == 2);
    REQUIRE(cell->attr("urn:inner\x1fid") == "42" && cell->attr("r") == "A7");
    REQUIRE(matches(Kind::End, "urn:inner", "c", 3));
    REQUIRE(matches(Kind::Start, "urn:outer", "c", 3));
    REQUIRE(matches(Kind::End, "urn:outer", "c", 3));
    REQUIRE(matches(Kind::Start, "", "row", 3));
    REQUIRE(matches(Kind::Start, "", "c", 4));
    REQUIRE(matches(Kind::End, "", "c", 4));
    REQUIRE(matches(Kind::End, "", "row", 3));
    REQUIRE(matches(Kind::Start, "urn:one", "c", 3));
    REQUIRE(matches(Kind::End, "urn:one", "c", 3));
    REQUIRE(matches(Kind::End, "urn:one", "row", 2));
    REQUIRE(matches(Kind::End, "urn:one", "sheet", 1));
    REQUIRE(reader.next()->kind == Kind::Finished);
    REQUIRE(memory.allocations() == allocations);

    std::string uri(512, 'x');
    std::string large = "<p:a xmlns:p='" + uri + "' p:id='a&amp;b&#10;c' plain='a\tb'>";
    large += "<p:b";
    for (unsigned i = 0; i < 40; ++i) large += " a" + std::to_string(i) + "='v'";
    large += "/></p:a>";
    opc::XmlPull fallback;
    REQUIRE(fallback.open(memory, large));
    auto a = fallback.next();
    REQUIRE(a && a->ns() == uri && a->attr(uri + "\x1fid") == "a&b\nc" && a->attr("plain") == "a b");
    auto b = fallback.next();
    REQUIRE(b && b->ns() == uri && b->attributes.size() == 40 && b->attr("a39") == "v");
    REQUIRE(fallback.next()->ns() == uri && fallback.next()->ns() == uri);
    REQUIRE(fallback.next()->kind == Kind::Finished);
    REQUIRE(opc::validate_xml(large));
    EnvAllocator limited(Limits{});
    REQUIRE(opc::validate_xml(limited, "<root a='1'/>") && !limited.allocations());
    auto rejected = opc::validate_xml(limited, large);
    REQUIRE(!rejected && rejected.error() == InternalError::BudgetExceeded);
    large.insert(large.find("/>"), " a0='duplicate'");
    REQUIRE(!opc::validate_xml(large));
    opc::XmlPull duplicate;
    REQUIRE(duplicate.open(memory, large) && duplicate.next() && !duplicate.next());

    // Rebinding through an opaque subtree must not leave a stale cache entry.
    opc::XmlPull opaque;
    REQUIRE(opaque.open(memory, "<x xmlns:p='one'><p:a/><p:a xmlns:p='two'><p:a/></p:a><p:a/></x>"));
    REQUIRE(opaque.next() && opaque.next()->ns() == "one" && opaque.next()->kind == Kind::End);
    auto skipped = opaque.next();
    REQUIRE(skipped && skipped->ns() == "two" && opaque.opaque(*skipped));
    REQUIRE(opaque.next()->ns() == "one");
    return 0;
}

static int blob_ownership(EnvAllocator& memory, BlobStore& store) {
    const std::string payload(16384, 'P');
    {
        auto a = store.copy(payload);
        auto b = store.copy(payload);
        REQUIRE(a && b && a->bytes().data() == b->bytes().data());
        auto current = store.copy(payload, Budget::private_chunks);
        REQUIRE(current && current->text() == payload && current->bytes().data() != a->bytes().data());
        const auto charged = memory.used(Budget::private_chunks);
        REQUIRE(charged >= payload.size());
        Blob snapshot = *current;
        *current = {};
        REQUIRE(snapshot.text() == payload && memory.used(Budget::private_chunks) == charged);
        const auto free = memory.limit(Budget::private_chunks) - charged;
        REQUIRE(memory.charge(Budget::private_chunks, free));
        REQUIRE(!store.copy(payload, Budget::private_chunks));
        memory.refund(Budget::private_chunks, free);
        REQUIRE(snapshot.text() == payload);
    }
    REQUIRE(memory.used(Budget::shared_baseline) == 0 && memory.used(Budget::private_chunks) == 0);
    {
        auto fill = [&](std::byte* data) -> Expected<void> {
            std::memcpy(data, payload.data(), payload.size());
            return {};
        };
        auto assembled = store.assemble(payload.size(), fill);
        const auto shared = memory.used(Budget::shared_baseline);
        REQUIRE(assembled && assembled->text() == payload && shared >= payload.size());
        REQUIRE(memory.used(Budget::staging) == 0);
        const auto remaining = memory.limit(Budget::shared_baseline) - shared;
        REQUIRE(memory.charge(Budget::shared_baseline, remaining));
        auto identical = store.assemble(payload.size(), fill);
        REQUIRE(identical && identical->bytes().data() == assembled->bytes().data());
        auto different = store.assemble(payload.size(), [&](std::byte* data) -> Expected<void> {
            std::memset(data, 0, payload.size());
            return {};
        });
        REQUIRE(!different && different.error() == InternalError::BudgetExceeded);
        memory.refund(Budget::shared_baseline, remaining);
        auto aborted = store.assemble(payload.size(), [](std::byte*) -> Expected<void> {
            return std::unexpected(InternalError::Cancelled);
        });
        REQUIRE(!aborted && aborted.error() == InternalError::Cancelled);
        REQUIRE(memory.used(Budget::shared_baseline) == shared && memory.used(Budget::staging) == 0);
#if !defined(__wasm__)
        std::atomic_uint failures{};
        std::array<std::thread, 8> workers;
        for (auto& worker : workers) worker = std::thread([&] {
            for (unsigned i = 0; i < 64; ++i) {
                auto shared_copy = store.copy(payload);
                auto edit = store.copy(payload, Budget::private_chunks);
                if (!shared_copy || !edit || shared_copy->bytes().data() != assembled->bytes().data() ||
                    edit->text() != payload || edit->bytes().data() == shared_copy->bytes().data()) ++failures;
            }
        });
        for (auto& worker : workers) worker.join();
        REQUIRE(!failures);
#endif
        // Unindexed assembly preserves budget accounting without deduplicating.
        auto unindexed = store.assemble_unindexed(payload.size(), fill);
        REQUIRE(unindexed && unindexed->text() == payload);
        REQUIRE(unindexed->bytes().data() != assembled->bytes().data());
        REQUIRE(memory.used(Budget::staging) == 0);
        const auto after_unindexed = memory.used(Budget::shared_baseline);
        REQUIRE(after_unindexed >= shared + payload.size());
        const auto rem = memory.limit(Budget::shared_baseline) - after_unindexed;
        REQUIRE(memory.charge(Budget::shared_baseline, rem));
        auto over = store.assemble_unindexed(payload.size(), fill);
        REQUIRE(!over && over.error() == InternalError::BudgetExceeded);
        REQUIRE(memory.used(Budget::staging) == 0);
        memory.refund(Budget::shared_baseline, rem);
        auto unindexed_abort = store.assemble_unindexed(payload.size(), [](std::byte*) -> Expected<void> {
            return std::unexpected(InternalError::Cancelled);
        });
        REQUIRE(!unindexed_abort && unindexed_abort.error() == InternalError::Cancelled);
        REQUIRE(memory.used(Budget::staging) == 0);
        REQUIRE(memory.used(Budget::shared_baseline) == after_unindexed);
    }
    REQUIRE(memory.used(Budget::shared_baseline) == 0 && memory.used(Budget::private_chunks) == 0);
    return 0;
}

int main() {
#ifdef OPENXML_INFLATE_PROBES
    REQUIRE(!joined_cold_read());
#endif
    REQUIRE(!relationship_lookup());
    REQUIRE(!optional_cell_index());
    REQUIRE(!incremental_pages());
#if !defined(__wasm__)
#if !defined(_WIN32)
    REQUIRE(test::worker_exit());
#endif
    REQUIRE(!lost_replace_receipt());
    REQUIRE(test::budget_boundaries(17, 3));
    REQUIRE(test::budget_boundaries(128, 42));
    REQUIRE(test::budget_boundaries(8193, 511));
    REQUIRE(test::budget_boundaries(1u << 20, 64));
    REQUIRE(test::budget_boundaries(SIZE_MAX / 4, SIZE_MAX / 4));
    REQUIRE(test::budget_boundaries(SIZE_MAX, SIZE_MAX / 3));
    REQUIRE(test::budget_boundaries(SIZE_MAX, SIZE_MAX / 8 + 1));
    REQUIRE(test::remote_refund());
    REQUIRE(test::blob_collision());
    REQUIRE(test::index_budget());
    REQUIRE(test::blob_lifetime());
    REQUIRE(test::blob_segment_boundaries());
    REQUIRE(test::credit_snapshot_race());
    REQUIRE(test::worker_dispatch());
#endif
    REQUIRE(!test_transactions());
    REQUIRE(!test_limits_and_schema());
#if OPENXML_ENABLE_WORD
    REQUIRE(!test_word_projection());
#endif
    Limits limits;
    limits.fill(128);
    EnvAllocator small(limits);
    for (unsigned i = 0; i < budget_count; ++i) {
        auto b = Budget(i);
        {
            Arena arena(small, b);
            REQUIRE(arena.reserve(128));
            REQUIRE(arena.take(8, 8));
            REQUIRE(!arena.take(121));
            auto rejected = small.allocate(b, 1);
            REQUIRE(!rejected && rejected.error() == (b == Budget::pinned_views ? InternalError::ViewPinBudget
                                                                               : InternalError::BudgetExceeded));
            REQUIRE(small.used(b) == 128);
        }
        REQUIRE(small.used(b) == 0);
    }
    Vec<uint64_t> v(small, Budget::undo);
    REQUIRE(v.push(17));
    REQUIRE(!v.reserve(SIZE_MAX) && v.size() == 1 && v[0] == 17);
    FlatMap<int, int> m(small, Budget::private_chunks);
    REQUIRE(m.insert(8, 4).value_or(false));
    REQUIRE(m.insert(3, 7).value_or(false));
    REQUIRE(!m.insert(8, 2).value_or(true));
    REQUIRE(*m.find(8) == 4 && *m.find(3) == 7 && !m.find(0));
    {
        Limits bulk_limits;
        bulk_limits.fill(64u << 10);
        EnvAllocator bulk_alloc(bulk_limits);
        {
            Vec<char> b(bulk_alloc, Budget::staging);
            REQUIRE(b.append("hello", 5));
            REQUIRE(b.append(" world", 6));
            REQUIRE(b.size() == 11 && std::string_view(b.data(), b.size()) == "hello world");
            REQUIRE(!b.append_uninitialized(SIZE_MAX));
            REQUIRE(b.size() == 11 && std::string_view(b.data(), b.size()) == "hello world");
        }
        REQUIRE(bulk_alloc.used(Budget::staging) == 0);
        {
            SlabArena slab(bulk_alloc, Budget::staging, 512);
            for (int i = 0; i < 40; ++i) REQUIRE(slab.take(64, 8));
            const auto after_grow = bulk_alloc.used(Budget::staging);
            REQUIRE(after_grow >= 2560);
            slab.reset();
            for (int i = 0; i < 40; ++i) REQUIRE(slab.take(64, 8));
            REQUIRE(bulk_alloc.used(Budget::staging) == after_grow);
            REQUIRE(!slab.take(128u << 10, 8));
        }
        REQUIRE(bulk_alloc.used(Budget::staging) == 0);
        {
            HashMap<uint32_t, uint64_t> hm(bulk_alloc, Budget::private_chunks);
            for (uint32_t i = 0; i < 250; ++i) {
                auto ins = hm.insert(i * 3 + 1, uint64_t(i) * 10);
                REQUIRE(ins && *ins);
            }
            REQUIRE(!hm.insert(4, 999).value_or(true));
            REQUIRE(hm.size() == 250);
            for (uint32_t i = 0; i < 250; ++i) {
                const auto* p = hm.find(i * 3 + 1);
                REQUIRE(p && *p == uint64_t(i) * 10);
            }
            REQUIRE(!hm.find(2));
        }
        REQUIRE(bulk_alloc.used(Budget::private_chunks) == 0);
    }
    REQUIRE(opc::initialize_schemas());
    using openxml::core::ElementFactory;
    REQUIRE(ElementFactory::IsRegistered("p", "http://schemas.openxmlformats.org/wordprocessingml/2006/main") ==
            bool(OPENXML_ENABLE_WORD));
    REQUIRE(ElementFactory::IsRegistered("worksheet", "http://schemas.openxmlformats.org/spreadsheetml/2006/main") ==
            bool(OPENXML_ENABLE_SHEET));
    REQUIRE(ElementFactory::IsRegistered("sld", "http://schemas.openxmlformats.org/presentationml/2006/main") ==
            bool(OPENXML_ENABLE_DECK));
    REQUIRE(!ElementFactory::IsRegistered("absent", "urn:unregistered"));
    REQUIRE(ElementFactory::IsRegistered("Choice", "http://schemas.openxmlformats.org/markup-compatibility/2006"));
#if OPENXML_ENABLE_SHEET
    constexpr auto ns = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
    auto cell = ElementFactory::CreateElementForParent("c", ns, {"CT_Cell"});
    REQUIRE(cell && cell->GetMetadata().cppClassName == "Cell");
    auto chain = ElementFactory::CreateElementForParent("c", ns, {"CT_CalcCell"});
    REQUIRE(chain && chain->GetMetadata().cppClassName == "CalculationCell");
    auto parsed = openxml::core::XmlReader::LoadFromXml(
        "<row xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><c r=\"A1\"/></row>");
    REQUIRE(parsed);
    auto* row = (*parsed)->As<openxml::core::OpenXmlCompositeElement>();
    REQUIRE(row && row->GetChildren().size() == 1 &&
            row->GetChildren()[0]->GetMetadata().cppClassName == "Cell");
#else
    constexpr auto disabledXml =
        "<row xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><c r=\"A1\"><v>7</v></c></row>";
    auto parsed = openxml::core::XmlReader::LoadFromXml(disabledXml);
    REQUIRE(parsed);
    auto* unknownRow = (*parsed)->As<openxml::core::OpenXmlUnknownElement>();
    REQUIRE(unknownRow && unknownRow->GetLocalName() == "row");
    REQUIRE(unknownRow->GetOuterXml().find("<v>7</v>") != std::string::npos);
    Limits disabledLimits;
    disabledLimits.fill(16u << 20);
    EnvAllocator disabledMemory(disabledLimits);
    opc::XmlPull disabledPull;
    REQUIRE(disabledPull.open(disabledMemory, disabledXml));
    auto disabledStart = disabledPull.next();
    REQUIRE(disabledStart && disabledStart->kind == opc::Event::Kind::Start);
    auto degraded = disabledPull.opaque(*disabledStart);
    REQUIRE(degraded && degraded->bytes == disabledXml);
    REQUIRE(disabledPull.next()->kind == opc::Event::Kind::Finished);
#endif
    limits.fill(16u << 20);
    EnvAllocator memory(limits);
    BlobStore store(memory);
    REQUIRE(!pull_namespaces(memory));
    REQUIRE(!cached_pull_events(memory));
    REQUIRE(!blob_ownership(memory, store));
    REQUIRE(!shared_part_pages(memory, store));
    opc::Parts parts(store);
    auto content = store.copy("<styles/>");
    REQUIRE(content);
    REQUIRE(parts.add_baseline("styles.xml", {}, opc::RawBytes{*content}));
    REQUIRE(parts.items[0].generation == 0);
    REQUIRE(!parts.add("STYLES.XML", {}, opc::RawBytes{*content}));
    REQUIRE(parts.promote(0, false));
    REQUIRE(parts.items[0].content.index() == 2);
    REQUIRE(parts.promote(0, true));
    REQUIRE(parts.items[0].content.index() == 3);
    REQUIRE(parts.replace(0, opc::RawBytes{*content}));
    REQUIRE(parts.items[0].content.index() == 1 && parts.items[0].generation == 3);
    auto zip = parts.save_zip();
    REQUIRE(zip && parts.open_zip(zip->bytes()));
    REQUIRE(parts.items[0].content.index() == 0 && parts.items[0].materialize(store)->text() == "<styles/>");
    auto validate = [&](std::string_view xml) {
        opc::XmlPull reader;
        if (!reader.open(memory, xml)) return false;
        for (;;) {
            auto e = reader.next();
            if (!e) return false;
            if (e->kind == opc::Event::Kind::Finished) return true;
        }
    };
    REQUIRE(validate("<ok>text&amp;<![CDATA[ok]]><b/></ok>"));
    REQUIRE(validate("\xEF\xBB\xBF<?xml version=\"1.0\"?><!-- ok --><root a='1' b=\"&amp;&lt;&gt;&quot;&apos;&#65;&#x42;\"><sub/></root>"));
    REQUIRE(!validate("<!DOCTYPE a><a/>"));
    REQUIRE(!validate("<!DOCTYPE x [<!ENTITY e SYSTEM 'file:///never'>]><x>&e;</x>"));
    REQUIRE(!validate("<a>&unknown;</a>"));
    REQUIRE(!validate("<a><b></a>"));
    REQUIRE(!validate("<a><!-- bad -- comment --></a>"));
    REQUIRE(!validate("<a>]]></a>"));
    REQUIRE(!validate("<a x=\"<\"/>"));
    REQUIRE(!validate("<a x=\"1\" x=\"2\"/>"));
    REQUIRE(!validate("<a x=\"1/>"));
    REQUIRE(!validate("<a>&#x0;</a>"));
    REQUIRE(!validate("<a>&#xD800;</a>"));
    REQUIRE(!validate("<a/>trailing"));
    REQUIRE(!validate("<a/><b/>"));
    REQUIRE(!validate("<!-- only comment -->"));
    REQUIRE(!validate("<a>"));
    std::string xml, tail;
    for (unsigned i = 0; i < 256; ++i) { xml += "<x>"; tail += "</x>"; }
    REQUIRE(validate(xml+tail));
    REQUIRE(!validate(xml+"<x/>"+tail));
    for (unsigned i = 256; i < 50000; ++i) xml += "<x>";
    REQUIRE(!validate(xml));
    constexpr auto raw = "<q:item xmlns:q='urn:foreign' a = '1'><!--x-->A&#x42;<![CDATA[c]]><x/></q:item>";
    opc::XmlPull pull;
    REQUIRE(pull.open(memory, raw));
    auto event = pull.next();
    REQUIRE(event && event->kind == opc::Event::Kind::Start);
    auto unknown = pull.opaque(*event);
    REQUIRE(unknown && unknown->bytes == raw);
    REQUIRE(pull.next()->kind == opc::Event::Kind::Finished);
    constexpr auto self_raw = "<q:empty xmlns:q=\"urn:foreign\" a=\"1\"/>";
    opc::XmlPull self_pull;
    REQUIRE(self_pull.open(memory, self_raw));
    auto se = self_pull.next();
    REQUIRE(se && se->kind == opc::Event::Kind::Start);
    auto self_unknown = self_pull.opaque(*se);
    REQUIRE(self_unknown && self_unknown->bytes == self_raw);
    REQUIRE(self_pull.next()->kind == opc::Event::Kind::Finished);
    // Unbound namespace prefix must be rejected by namespace-aware XmlPull.
    REQUIRE(!validate("<q:empty a=\"1\"/>"));
    REQUIRE(!validate("<a bad:field='1'/>"));
    REQUIRE(!validate("<a xmlns:p='urn:n' xmlns:q='urn:n' p:x='1' q:x='2'/>"));
    REQUIRE(!validate("<p:a:b xmlns:p='urn:p'/>"));
    REQUIRE(!validate("<root><a xmlns:p='urn:p'/><p:b/></root>"));
    REQUIRE(!validate("<sheet xmlns='http://schemas.openxmlformats.org/spreadsheetml/2006/main'>"
                      "<dimension ref='A1:XFE2'/></sheet>"));
    // Prime the name cache and leave enough trailing bytes for short-token probes.
    for (auto bad : {"<a x='1' x='2'></a>", "<a y='1' p:x='1' q:x='2'></a>", "<a z:x='1'></a>",
                     "<a x='&bad;'></a>", "<a x='<'></a>", "<a>]]></a>", "<a></q>", "<a>&bad;</a>"}) {
        std::string input = "<r xmlns:p='u' xmlns:q='u'><a/>";
        REQUIRE(!validate(input + bad + "<padding>............</padding></r>"));
    }
    REQUIRE(!validate("<sheet xmlns='http://schemas.openxmlformats.org/spreadsheetml/2006/main'>"
                      "<dimension ref='A1'/><dimension ref='XFE2'></dimension></sheet>"));
    // Direct stack-allocated validate_xml positive and negative cases.
    REQUIRE(opc::validate_xml("<ok>\xE4\xB8\xAD\xE6\x96\x87\xEF\xBF\xBD<a b='1'/></ok>"));
    REQUIRE(!opc::validate_xml("<ok>\xE0\x9F\x80</ok>"));
    REQUIRE(!opc::validate_xml("<ok>\xED\xA0\x80</ok>"));
    REQUIRE(!opc::validate_xml("<ok>\xEF\xBF\xBE</ok>"));
    REQUIRE(!opc::validate_xml("<ok>\xEF\xBF\xBF</ok>"));
    // Exhaustive PCLMULQDQ CRC-32 parity against zlib::crc32 across lengths and unaligned offsets.
    {
        std::vector<std::byte> buf(65537u + 16u);
        for (std::size_t i = 0; i < buf.size(); ++i) {
            buf[i] = static_cast<std::byte>((i * 131u + 17u) & 0xFFu);
        }
        std::vector<std::size_t> lengths;
        for (std::size_t n = 0; n <= 300u; ++n) lengths.push_back(n);
        for (std::size_t n : {std::size_t(511), std::size_t(512), std::size_t(513),
                              std::size_t(1024), std::size_t(4096), std::size_t(65537)}) {
            lengths.push_back(n);
        }
        for (std::size_t off = 0; off < 16u; ++off) {
            for (std::size_t n : lengths) {
                const auto* p = buf.data() + off;
                const auto got = opc::crc32_ieee(p, n);
                const auto exp = static_cast<std::uint32_t>(
                    crc32(0u, reinterpret_cast<const Bytef*>(p), static_cast<uInt>(n)));
                REQUIRE(got == exp);
            }
        }
    }
    // Validate lazy RuleIndex path hashing and dirty XML DEFLATE round-tripping.
    {
        Limits limits;
        limits.fill(16u << 20);
        Environment env(limits);
        std::string large_sheet = R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)";
        for (int r = 1; r <= 60; ++r) {
            large_sheet += "<row r=\"" + std::to_string(r) + "\"><c r=\"A" + std::to_string(r) +
                           "\"><v>" + std::to_string(r * 17) + "</v></c></row>";
        }
        large_sheet += "</sheetData></worksheet>";
        REQUIRE(large_sheet.size() > 1024u);
        const std::string strict_bad_wb =
            R"(<workbook xmlns="http://purl.oclc.org/ooxml/spreadsheetml/main"><sheets/><sheets/></workbook>)";
        const std::string tiny_sheet =
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData/></worksheet>)";
        const std::string flat =
            std::string(R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage">)") +
            R"(<pkg:part pkg:name="/xl/workbook.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"><pkg:xmlData>)" + strict_bad_wb + "</pkg:xmlData></pkg:part>" +
            R"(<pkg:part pkg:name="/xl/worksheets/sheet1.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"><pkg:xmlData>)" + large_sheet + "</pkg:xmlData></pkg:part>" +
            R"(<pkg:part pkg:name="/xl/worksheets/sheet2.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"><pkg:xmlData>)" + tiny_sheet + "</pkg:xmlData></pkg:part>" +
            "</pkg:package>";
        Document doc(env);
        REQUIRE(doc.open_package(std::as_bytes(std::span(flat)), true, false, {}));
        ValidationReport base_report{};
        REQUIRE(doc.validate(base_report));
        REQUIRE(base_report.historical == 3u && base_report.introduced == 0u);
        auto saved = doc.save_zip({});
        REQUIRE(saved && saved->bytes().size() < flat.size());
        // Verify local header compression method: large sheet1 -> DEFLATE (8), tiny sheet2 -> STORE (0).
        auto find_method = [](Bytes zip, std::string_view name) -> int {
            std::size_t off = 0;
            while (off + 30 <= zip.size()) {
                uint32_t sig = 0;
                std::memcpy(&sig, zip.data() + off, 4);
                if (sig != 0x04034b50u) break;
                uint16_t method = 0, nlen = 0, elen = 0;
                uint32_t csize = 0;
                std::memcpy(&method, zip.data() + off + 8, 2);
                std::memcpy(&csize, zip.data() + off + 18, 4);
                std::memcpy(&nlen, zip.data() + off + 26, 2);
                std::memcpy(&elen, zip.data() + off + 28, 2);
                std::string_view ename(reinterpret_cast<const char*>(zip.data() + off + 30), nlen);
                if (ename == name) return method;
                off += 30u + nlen + elen + csize;
            }
            return -1;
        };
        REQUIRE(find_method(saved->bytes(), "xl/worksheets/sheet1.xml") == 8);
        REQUIRE(find_method(saved->bytes(), "xl/worksheets/sheet2.xml") == 0);
        // Reopen through single-pass open_zip_package and verify exact validation delta.
        Document reopened(env);
        REQUIRE(reopened.open_package(saved->bytes(), false, false, {}));
        REQUIRE(reopened.part("xl/worksheets/sheet1.xml", {})->text() == large_sheet);
        // Transient materialization of a compressed part skips shared_baseline indexing.
        {
            opc::Parts raw_parts(env.blobs);
            REQUIRE(raw_parts.open_zip(saved->bytes()));
            auto idx = raw_parts.find("xl/worksheets/sheet1.xml");
            REQUIRE(idx && raw_parts.items[*idx].content.index() == 0);
            const auto baseline_before = env.memory.used(Budget::shared_baseline);
            auto transient = raw_parts.items[*idx].materialize_unindexed(env.blobs);
            REQUIRE(transient && transient->text() == large_sheet);
            REQUIRE(env.memory.used(Budget::shared_baseline) == baseline_before);
        }
        ValidationReport reopen_report{};
        REQUIRE(reopened.validate(reopen_report));
        REQUIRE(reopen_report.historical == 3u && reopen_report.current == 3u && reopen_report.introduced == 0u);
        // Introduce DuplicateChild on sheet1 and verify introduced == 1.
        std::string bad_sheet =
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData/><sheetData/></worksheet>)";
        REQUIRE(reopened.write_xml(nullptr, "xl/worksheets/sheet1.xml", bad_sheet));
        ValidationReport err_report{};
        REQUIRE(reopened.validate(err_report));
        REQUIRE(err_report.introduced == 1u);
        // Introduce BadValue (Enum conformance) on workbook.xml -> introduced == 2.
        REQUIRE(reopened.write_xml(nullptr, "xl/workbook.xml",
            R"(<workbook xmlns="http://purl.oclc.org/ooxml/spreadsheetml/main" conformance="bogus"><sheets/><sheets/></workbook>)"));
        ValidationReport val_report{};
        REQUIRE(reopened.validate(val_report));
        REQUIRE(val_report.introduced == 2u);
        // Replace workbook.xml with wrong root element to verify BadRoot (plus DuplicateChild on sheet1).
        REQUIRE(reopened.write_xml(nullptr, "xl/workbook.xml",
            R"(<wrong xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"/>)"));
        ValidationReport root_report{};
        REQUIRE(reopened.validate(root_report));
        REQUIRE(root_report.introduced == 2u);
    }
    // Linear-time pattern engine: UTF-8 spans, ReDoS linearity, dead-state pruning, cancel/budget retry, and v4 schema pattern validation.
    {
        Limits limits;
        limits.fill(16u << 20);
        EnvAllocator env_alloc(limits);

        // 1. UTF-8 multibyte '.' and exact byte spans.
        auto dot = Pattern::compile(".");
        REQUIRE(dot);
        auto dot_cn = dot->full_match("\xE4\xB8\xAD"); // "中" (3 bytes)
        REQUIRE(dot_cn && *dot_cn);
        auto dot_two = dot->full_match("\xE4\xB8\xAD\xE6\x96\x87"); // "中文"
        REQUIRE(dot_two && !*dot_two);

        auto word_pat = Pattern::compile("(\xE7\x94\xB2\xE6\x96\xB9|\xE4\xB9\x99\xE6\x96\xB9):([A-Za-z0-9]+)");
        REQUIRE(word_pat);
        const std::string utf8_text = "\xE7\x94\xB2\xE6\x96\xB9:Alpha \xE4\xB9\x99\xE6\x96\xB9:Beta";
        std::vector<PatternMatch> found;
        auto nfound = word_pat->find_all(
            utf8_text, &found,
            [](void* ctx, const PatternMatch& m) noexcept -> bool {
                static_cast<std::vector<PatternMatch>*>(ctx)->push_back(m);
                return true;
            });
        REQUIRE(nfound && *nfound == 2u && found.size() == 2u);
        REQUIRE(utf8_text.substr(found[0].begin(), found[0].length()) == "\xE7\x94\xB2\xE6\x96\xB9:Alpha");
        REQUIRE(utf8_text.substr(found[0].groups[2].begin, found[0].groups[2].end - found[0].groups[2].begin) == "Alpha");
        REQUIRE(utf8_text.substr(found[1].groups[2].begin, found[1].groups[2].end - found[1].groups[2].begin) == "Beta");

        // 2. ReDoS linear step scaling on doubling inputs.
        auto redos = Pattern::compile("(a+)+$");
        REQUIRE(redos);
        std::uint64_t steps_28 = 0, steps_500 = 0, steps_1000 = 0;
        auto r28 = redos->full_match(std::string(28, 'a') + "!", {}, &env_alloc, Budget::decompress, &steps_28);
        auto r500 = redos->full_match(std::string(500, 'a') + "!", {}, &env_alloc, Budget::decompress, &steps_500);
        auto r1000 = redos->full_match(std::string(1000, 'a') + "!", {}, &env_alloc, Budget::decompress, &steps_1000);
        REQUIRE(r28 && !*r28 && r500 && !*r500 && r1000 && !*r1000);
        REQUIRE(steps_500 > 0 && steps_1000 < steps_500 * 3u);

        // 3. Repeated failed lookahead in find_all must stay linear (not quadratic).
        auto look = Pattern::compile("a+b|a");
        REQUIRE(look);
        std::uint64_t look_500 = 0, look_1000 = 0;
        auto c500 = look->find_all(std::string(500, 'a'), nullptr, nullptr, {}, &env_alloc, Budget::decompress, &look_500);
        auto c1000 = look->find_all(std::string(1000, 'a'), nullptr, nullptr, {}, &env_alloc, Budget::decompress, &look_1000);
        REQUIRE(c500 && *c500 == 500u && c1000 && *c1000 == 1000u);
        REQUIRE(look_500 > 0 && look_1000 < look_500 * 3u);

        // 4. Reject unsupported backtracking syntax and oversized repeats.
        REQUIRE(!Pattern::compile("(a)\\1"));
        REQUIRE(!Pattern::compile("(?=a)a"));
        REQUIRE(!Pattern::compile("(unclosed"));
        REQUIRE(!Pattern::compile("a{5,2}"));
        PatternLimits small_lim{};
        small_lim.max_repeat = 8;
        auto too_big = Pattern::compile("a{16}", {}, small_lim);
        REQUIRE(!too_big && too_big.error() == InternalError::SecurityLimit);

        // 5. Cancellation, step-budget exhaustion, memory-budget exhaustion, and clean retry.
        std::atomic_bool cancelled{true};
        PatternLimits cancel_lim{};
        cancel_lim.cancel.flag = &cancelled;
        auto aborted = redos->full_match(std::string(200, 'a') + "!", cancel_lim, &env_alloc);
        REQUIRE(!aborted && aborted.error() == InternalError::Cancelled);
        cancelled = false;
        auto retried = redos->full_match(std::string(200, 'a'), cancel_lim, &env_alloc);
        REQUIRE(retried && *retried);

        PatternLimits tight_steps{};
        tight_steps.max_steps = 50;
        auto step_hit = redos->full_match(std::string(200, 'a') + "!", tight_steps, &env_alloc);
        REQUIRE(!step_hit && step_hit.error() == InternalError::SecurityLimit);
        auto step_retry = redos->full_match(std::string(200, 'a'), {}, &env_alloc);
        REQUIRE(step_retry && *step_retry);

        const auto avail = env_alloc.limit(Budget::decompress) - env_alloc.used(Budget::decompress);
        REQUIRE(env_alloc.charge(Budget::decompress, avail));
        auto oom = redos->full_match("aaa", {}, &env_alloc);
        REQUIRE(!oom && oom.error() == InternalError::BudgetExceeded);
        env_alloc.refund(Budget::decompress, avail);
        auto oom_retry = redos->full_match("aaa", {}, &env_alloc);
        REQUIRE(oom_retry && *oom_retry);

        // 6. v4 streaming schema validation enforces Pattern facets (accepts FF, rejects GG).
        Environment env(limits);
        const std::string good_doc =
            R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage">)"
            R"(<pkg:part pkg:name="/word/document.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"><pkg:xmlData>)"
            R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:background w:themeShade="FF"/><w:body><w:p/></w:body></w:document>)"
            R"(</pkg:xmlData></pkg:part></pkg:package>)";
        Document wdoc(env);
        REQUIRE(wdoc.open_package(std::as_bytes(std::span(good_doc)), true, false, {}));
        ValidationReport ok_rep{};
        REQUIRE(wdoc.validate(ok_rep));
        REQUIRE(ok_rep.historical == 0u && ok_rep.introduced == 0u);
        REQUIRE(wdoc.write_xml(nullptr, "word/document.xml",
            R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:background w:themeShade="GG"/><w:body><w:p/></w:body></w:document>)"));
        ValidationReport bad_rep{};
        REQUIRE(wdoc.validate(bad_rep));
        REQUIRE(bad_rep.introduced == 1u);
    }
    // High-compression XML falls back to STORE when DEFLATE exceeds the 100x reopen limit.
    {
        Limits limits;
        limits.fill(16u << 20);
        Environment env(limits);
        const std::string hyper_sheet =
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)" +
            std::string(65536, ' ') + "</sheetData></worksheet>";
        const std::string normal_sheet =
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)"
            R"(<row r="1"><c r="A1"><v>1</v></c></row>)" +
            std::string(2048, ' ') + "</sheetData></worksheet>";
        const std::string flat =
            R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage">)"
            R"(<pkg:part pkg:name="/xl/worksheets/sheet1.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"><pkg:xmlData>)" +
            hyper_sheet +
            R"(</pkg:xmlData></pkg:part>)"
            R"(<pkg:part pkg:name="/xl/worksheets/sheet2.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"><pkg:xmlData>)" +
            normal_sheet +
            R"(</pkg:xmlData></pkg:part></pkg:package>)";
        Document doc(env);
        REQUIRE(doc.open_package(std::as_bytes(std::span(flat)), true, false, {}));
        auto saved = doc.save_zip({});
        REQUIRE(saved);
        auto find_method = [](Bytes zip, std::string_view name) -> int {
            std::size_t off = 0;
            while (off + 30 <= zip.size()) {
                uint32_t sig = 0;
                std::memcpy(&sig, zip.data() + off, 4);
                if (sig != 0x04034b50u) break;
                uint16_t method = 0, nlen = 0, elen = 0;
                uint32_t csize = 0;
                std::memcpy(&method, zip.data() + off + 8, 2);
                std::memcpy(&csize, zip.data() + off + 18, 4);
                std::memcpy(&nlen, zip.data() + off + 26, 2);
                std::memcpy(&elen, zip.data() + off + 28, 2);
                std::string_view ename(reinterpret_cast<const char*>(zip.data() + off + 30), nlen);
                if (ename == name) return method;
                off += 30u + nlen + elen + csize;
            }
            return -1;
        };
        REQUIRE(find_method(saved->bytes(), "xl/worksheets/sheet1.xml") == 0);
        REQUIRE(find_method(saved->bytes(), "xl/worksheets/sheet2.xml") == 8);
        REQUIRE(opc::validate_package(env.memory, saved->bytes()));
        Document reopened(env);
        REQUIRE(reopened.open_package(saved->bytes(), false, false, {}));
        REQUIRE(reopened.part("xl/worksheets/sheet1.xml", {})->text() == hyper_sheet);
    }
    // XmlPull namespace decoding, explicit xml binding, validate_xml parity, and 65+ ns overflow.
    {
        Limits limits;
        limits.fill(16u << 20);
        EnvAllocator alloc(limits);
        auto check_both = [&](std::string_view xml, bool expect_ok) -> int {
            auto vr = opc::validate_xml(alloc, xml);
            if (expect_ok) {
                REQUIRE(vr);
            } else {
                REQUIRE(!vr);
            }
            opc::XmlPull pull;
            auto opened = pull.open(alloc, xml);
            bool ok = bool(opened);
            while (ok) {
                auto ev = pull.next();
                if (!ev) { ok = false; break; }
                if (ev->kind == opc::Event::Kind::Finished) break;
            }
            REQUIRE(ok == expect_ok);
            return 0;
        };
        // Explicit valid xmlns:xml allowed; wrong URI or non-xml prefix binding rejected.
        REQUIRE(!check_both(R"(<r xml:space="preserve"/>)", true));
        REQUIRE(!check_both(R"(<r xmlns:xml="http://www.w3.org/XML/1998/namespace" xml:space="preserve"/>)", true));
        REQUIRE(!check_both(R"(<r xmlns:xml="urn:wrong"/>)", false));
        REQUIRE(!check_both(R"(<r xmlns:a="http://www.w3.org/XML/1998/namespace"/>)", false));
        // Decoded namespace URI entities expand identically and catch alias duplicates.
        {
            const std::string decoded_ns = R"(<r xmlns:a="urn:p&#49;"><a:t/></r>)";
            REQUIRE(opc::validate_xml(alloc, decoded_ns));
            opc::XmlPull pull;
            REQUIRE(pull.open(alloc, decoded_ns));
            auto e0 = pull.next(); REQUIRE(e0 && e0->kind == opc::Event::Kind::Start);
            auto e1 = pull.next(); REQUIRE(e1 && e1->kind == opc::Event::Kind::Start);
            REQUIRE(e1->ns() == "urn:p1" && e1->local() == "t");
        }
        REQUIRE(!check_both(R"(<r xmlns:a="urn:p&#49;" xmlns:b="urn:p1" a:i="1" b:i="2"/>)", false));
        // validate_xml catches unbound element/attribute prefixes and expanded duplicate attributes.
        REQUIRE(!check_both(R"(<q:empty/>)", false));
        REQUIRE(!check_both(R"(<r q:a="1"/>)", false));
        REQUIRE(!check_both(R"(<r xmlns:a="urn:x" xmlns:b="urn:x" a:k="1" b:k="2"/>)", false));
        REQUIRE(!check_both(R"(<r xmlns:a="urn:x" xmlns:b="urn:y" a:k="1" b:k="2"/>)", true));
        // 64, 65 namespace declarations and nested scope exit work identically in both paths.
        std::string ns64 = "<r", ns65 = "<r";
        for (int i = 0; i < 64; ++i) ns64 += " xmlns:p" + std::to_string(i) + "=\"urn:" + std::to_string(i) + "\"";
        ns64 += "><p63:ok/></r>";
        for (int i = 0; i < 65; ++i) ns65 += " xmlns:p" + std::to_string(i) + "=\"urn:" + std::to_string(i) + "\"";
        ns65 += "><p64:ok/></r>";
        REQUIRE(!check_both(ns64, true));
        REQUIRE(!check_both(ns65, true));
        std::string nested = "<r><c";
        for (int i = 0; i < 65; ++i) nested += " xmlns:p" + std::to_string(i) + "=\"urn:" + std::to_string(i) + "\"";
        nested += "/><d xmlns:p64=\"urn:fresh\"><p64:ok/></d></r>";
        REQUIRE(!check_both(nested, true));
        // Exhausted decompress budget rejects 65-namespace overflow cleanly in both paths.
        {
            Limits tiny;
            tiny.fill(512u * sizeof(void*));
            EnvAllocator tiny_alloc(tiny);
            auto vr = opc::validate_xml(tiny_alloc, ns65);
            REQUIRE(!vr && vr.error() == InternalError::BudgetExceeded);
        }
    }
    // External Flat OPC preserves inherited prefixes referenced only in mc:Ignorable / mc:MustUnderstand.
    {
        Limits limits;
        limits.fill(16u << 20);
        Environment env(limits);
        const std::string ext_flat =
            R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage" xmlns:w14="http://schemas.microsoft.com/office/word/2010/wordml">)"
            R"(<pkg:part pkg:name="/word/document.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"><pkg:xmlData>)"
            R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006" mc:Ignorable="w14"><w:body/></w:document>)"
            R"(</pkg:xmlData></pkg:part></pkg:package>)";
        Document doc(env);
        REQUIRE(doc.open_package(std::as_bytes(std::span(ext_flat)), true, false, {}));
        auto xml = doc.part("word/document.xml", {})->text();
        REQUIRE(xml.find(R"(xmlns:w14="http://schemas.microsoft.com/office/word/2010/wordml")") != std::string_view::npos);
        // Local shadowing must not duplicate outer declaration.
        const std::string shadowed_flat =
            R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage" xmlns:w14="urn:outer">)"
            R"(<pkg:part pkg:name="/word/document.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"><pkg:xmlData>)"
            R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006" xmlns:w14="urn:inner" mc:Ignorable="w14"><w:body/></w:document>)"
            R"(</pkg:xmlData></pkg:part></pkg:package>)";
        Document sdoc(env);
        REQUIRE(sdoc.open_package(std::as_bytes(std::span(shadowed_flat)), true, false, {}));
        auto sxml = sdoc.part("word/document.xml", {})->text();
        REQUIRE(sxml.find(R"(xmlns:w14="urn:inner")") != std::string_view::npos);
        REQUIRE(sxml.find("urn:outer") == std::string_view::npos);
    }
    // Parallel worker spawn failure falls back cleanly to serial execution with zero leak.
    {
        Limits limits;
        limits.fill(16u << 20);
        Environment env(limits);
        std::string big_part =
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)";
        for (int i = 0; i < 4000; ++i) {
            big_part += R"(<row r=")" + std::to_string(i + 1) + R"("><c r="A)" + std::to_string(i + 1) + R"("><v>)" +
                        std::to_string(i) + "</v></c></row>";
        }
        big_part += "</sheetData></worksheet>";
        const std::string flat =
            R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage">)"
            R"(<pkg:part pkg:name="/xl/worksheets/sheet1.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"><pkg:xmlData>)" +
            big_part +
            R"(</pkg:xmlData></pkg:part>)"
            R"(<pkg:part pkg:name="/xl/worksheets/sheet2.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"><pkg:xmlData>)" +
            big_part +
            R"(</pkg:xmlData></pkg:part></pkg:package>)";
        Document src(env);
        REQUIRE(src.open_package(std::as_bytes(std::span(flat)), true, false, {}));
        auto saved = src.save_zip({});
        REQUIRE(saved);
        for (int fail_at : {0, 1}) {
            opc::set_parallel_spawn_fail_after_for_test(fail_at);
            REQUIRE(opc::validate_package(env.memory, saved->bytes()));
            Document opened(env);
            REQUIRE(opened.open_package(saved->bytes(), false, false, {}));
            ValidationReport rep{};
            REQUIRE(opened.validate(rep));
            REQUIRE(rep.introduced == 0u);
        }
        opc::set_parallel_spawn_fail_after_for_test(-1);
        REQUIRE(env.memory.used(Budget::decompress) == 0u);
    }
    // ISO/IEC 29500-3 Markup Compatibility prefix declarations.
    {
        Limits limits;
        limits.fill(16u << 20);
        Environment env(limits);
        auto check_sheet_xml = [&](std::string_view xml, uint64_t expect_issues) -> bool {
            Document doc(env);
            const std::string flat =
                R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage">)"
                R"(<pkg:part pkg:name="/xl/worksheets/sheet1.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"><pkg:xmlData>)" +
                std::string(xml) +
                R"(</pkg:xmlData></pkg:part></pkg:package>)";
            if (!doc.open_package(std::as_bytes(std::span(flat)), true, false, {})) return false;
            ValidationReport rep{};
            if (!doc.validate(rep)) return false;
            if (rep.current != expect_issues) {
                std::fprintf(stderr, "mc prefix test: current=%llu expected=%llu\n",
                             static_cast<unsigned long long>(rep.current),
                             static_cast<unsigned long long>(expect_issues));
                return false;
            }
            return true;
        };
        // Valid: mc:Ignorable with declared prefix (including attribute appearing before xmlns).
        REQUIRE(check_sheet_xml(
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006" xmlns:x14="http://schemas.microsoft.com/office/spreadsheetml/2009/9/main" mc:Ignorable="x14"><sheetData/></worksheet>)",
            0u));
        REQUIRE(check_sheet_xml(
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006" mc:Ignorable="x14" xmlns:x14="http://schemas.microsoft.com/office/spreadsheetml/2009/9/main"><sheetData/></worksheet>)",
            0u));
        REQUIRE(check_sheet_xml(
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006" xmlns:x14="http://schemas.microsoft.com/office/spreadsheetml/2009/9/main" mc:Ignorable="x14" mc:MustUnderstand="x14" mc:ProcessContent="x14:ext"><mc:AlternateContent><mc:Choice Requires="x14"/><mc:Fallback/></mc:AlternateContent><sheetData/></worksheet>)",
            0u));
        // Invalid: renamed ns1:Ignorable="x14" with missing xmlns:x14 (Excel 0x808c0002 failure mode).
        REQUIRE(check_sheet_xml(
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:ns1="http://schemas.openxmlformats.org/markup-compatibility/2006" ns1:Ignorable="x14"><sheetData/></worksheet>)",
            1u));
        // Invalid: undeclared prefixes in MustUnderstand, ProcessContent, and mc:Choice/@Requires.
        REQUIRE(check_sheet_xml(
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006" mc:MustUnderstand="x99"><sheetData/></worksheet>)",
            1u));
        REQUIRE(check_sheet_xml(
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006" mc:ProcessContent="x99:el"><sheetData/></worksheet>)",
            1u));
        REQUIRE(check_sheet_xml(
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006"><mc:AlternateContent><mc:Choice Requires="x99"/><mc:Fallback/></mc:AlternateContent><sheetData/></worksheet>)",
            1u));
    }
    return 0;
}
