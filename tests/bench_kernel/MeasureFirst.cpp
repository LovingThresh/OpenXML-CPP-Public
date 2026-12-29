// Linux only. Link against the kernel objects with GNU ld --wrap.
#include "Handles.hpp"
#include "deck/DeckInternal.hpp"
#include "ox/Package.hpp"
#include <zlib.h>
#include <barrier>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <random>
#include <string_view>
#include <thread>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); std::abort(); } } while (0)
using Clock = std::chrono::steady_clock;
using Samples = std::vector<double>;
static double us(Clock::time_point t) {
    return std::chrono::duration<double, std::micro>(Clock::now()-t).count();
}
static double batch_time_us(bool cpu) {
    if (cpu) {
        timespec ts{};
        CHECK(!clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts));
        return static_cast<double>(ts.tv_sec) * 1e6 + static_cast<double>(ts.tv_nsec) / 1e3;
    }
    return std::chrono::duration<double, std::micro>(Clock::now().time_since_epoch()).count();
}
static void report(const char* name, Samples s) {
    std::sort(s.begin(), s.end());
    std::printf(" %s_us=%.3f/%.3f", name, s[(s.size()-1)/2], s[(99*s.size()-1)/100]);
}

static thread_local pthread_mutex_t* doc_gate;
static thread_local pthread_mutex_t* reader_gate;
static thread_local Clock::time_point acquired;
static thread_local double held, waited;
static thread_local std::barrier<>* readers;
static thread_local ox::BlobStore* blobs;
static std::atomic_size_t inflates, peak;
extern "C" {
int __real_pthread_mutex_lock(pthread_mutex_t*);
int __real_pthread_mutex_unlock(pthread_mutex_t*);
int __wrap_pthread_mutex_lock(pthread_mutex_t* p) {
    const auto addr = reinterpret_cast<uintptr_t>(p);
    if (p == reader_gate || (blobs && addr - reinterpret_cast<uintptr_t>(blobs) < sizeof(*blobs))) {
        auto start = Clock::now();
        int rc = __real_pthread_mutex_lock(p);
        waited += us(start);
        return rc;
    }
    int rc = __real_pthread_mutex_lock(p);
    if (p == doc_gate) acquired = Clock::now();
    return rc;
}
int __wrap_pthread_mutex_unlock(pthread_mutex_t* p) {
    if (p == doc_gate) held += us(acquired);
    return __real_pthread_mutex_unlock(p);
}
size_t __real_fwrite(const void*, size_t, size_t, FILE*);
size_t __wrap_fwrite(const void* p, size_t s, size_t n, FILE* f) {
    if (readers) {
        std::exchange(readers, nullptr)->arrive_and_wait();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return __real_fwrite(p,s,n,f);
}
int __real_inflate(z_streamp, int);
int __wrap_inflate(z_streamp z, int flush) {
    if (blobs && !z->total_in) {
        ++inflates;
        auto used = blobs->memory.used(ox::Budget::decompress);
        auto prev = peak.load();
        while (used > prev && !peak.compare_exchange_weak(prev, used)) {}
    }
    return __real_inflate(z,flush);
}
}
openxml_str_t sv(const char* p) noexcept {
    openxml_str_t s{};
    s.ptr = p;
    s.byte_len = static_cast<uint32_t>(std::strlen(p));
    return s;
}

openxml_str_t sv(const std::string& str) noexcept {
    openxml_str_t s{};
    s.ptr = str.data();
    s.byte_len = static_cast<uint32_t>(str.size());
    return s;
}

static void stream(openxml_env_t* env, const std::string& path) {
    openxml_doc_t* doc{};
    CHECK(!openxml_doc_create(env, &doc));
    openxml_view_t* old{};
    CHECK(!openxml_view_acquire(doc,&old));
    // Two worksheets each containing a repeated 1 KiB string and an empty string.
    std::string pool = "namerowsAB" + std::string(1024, 'X');
    std::vector<openxml_value_node_t> nodes;
    auto add = [&](uint32_t parent, uint8_t kind, uint32_t key = 0, uint32_t len = 0,
                   uint32_t text = 0, uint32_t bytes = 0) {
        auto& n = nodes.emplace_back();
        n.parent_idx = parent;
        n.kind = kind;
        n.key_offset = key;
        n.key_len = len;
        n.text_offset = text;
        n.text_len = bytes;
        return static_cast<uint32_t>(nodes.size() - 1);
    };
    add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
    for (uint32_t i = 0; i < 2; ++i) {
        auto sheet = add(0, OPENXML_VALUE_KIND_OBJECT);
        add(sheet, OPENXML_VALUE_KIND_TEXT, 0, 4, 8 + i, 1);
        auto rows = add(sheet, OPENXML_VALUE_KIND_ARRAY, 4, 4);
        auto row = add(rows, OPENXML_VALUE_KIND_ARRAY);
        for (unsigned col = 0; col < 64; ++col) add(row, OPENXML_VALUE_KIND_TEXT, 0, 0, 10, 1024);
        add(row, OPENXML_VALUE_KIND_TEXT);
    }
    openxml_value_tree_t tree{};
    tree.hdr.struct_size = sizeof(tree);
    tree.nodes.ptr = nodes.data();
    tree.nodes.len = static_cast<uint32_t>(nodes.size());
    tree.nodes.elem_stride = sizeof(nodes[0]);
    tree.utf8_pool = sv(pool);
    openxml_cmd_sheet_stream_write_t req{};
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = 5;
    req.path = sv(path);
    req.sheets = &tree;
    req.string_storage = sv("shared");
    req.overwrite = OPENXML_TRIBOOL_YES;
    openxml_edit_receipt_t receipt{};
    Samples gate, view, state, borrow, view_wait, state_wait;
    ox::abi::Pin pin(doc);
    for (int i=0; i<100; ++i) {
        std::barrier start(4);
        std::thread a([&] {
            openxml_view_t* v{};
            reader_gate = pin->gate.native_handle();
            start.arrive_and_wait();
            auto t = Clock::now();
            CHECK(!openxml_view_acquire(doc,&v));
            view.push_back(us(t));
            view_wait.push_back(waited);
            openxml_view_release(v);
        });
        std::thread b([&] {
            uint32_t s{};
            uint64_t r{};
            reader_gate = pin->gate.native_handle();
            start.arrive_and_wait();
            auto t = Clock::now();
            CHECK(!openxml_doc_state(doc,&s,&r));
            state.push_back(us(t));
            state_wait.push_back(waited);
        });
        std::thread c([&] {
            openxml_borrow_t snapshot{};
            reader_gate = pin->gate.native_handle();
            start.arrive_and_wait();
            auto t = Clock::now();
            CHECK(!openxml_view_borrow(old,&snapshot));
            borrow.push_back(us(t));
        });
        doc_gate = pin->gate.native_handle();
        held = 0;
        readers = &start;
        CHECK(!openxml_cmd_exec_cancelable(doc,nullptr,OPENXML_OP_SHEET_CELLS_STREAM_WRITE,
                                            &req,&receipt,nullptr,nullptr));
        doc_gate = nullptr;
        CHECK(!readers && held > 0);
        gate.push_back(held);
        a.join(); b.join(); c.join();
    }
    report("gate",gate); report("view",view); report("state",state); report("old",borrow);
    report("view_wait",view_wait); report("state_wait",state_wait);
    std::puts("");
    openxml_view_release(old);
    openxml_doc_release(doc);
}

static void cold(int n, bool same) {
    ox::Limits limits;
    limits.fill(256u<<20);
    ox::EnvAllocator memory(limits);
    ox::BlobStore store(memory);
    auto mem = memory.allocate(ox::Budget::shared_baseline, sizeof(ox::opc::InflateCache));
    CHECK(mem);
    ox::opc::InflateCacheRef cache(std::construct_at(static_cast<ox::opc::InflateCache*>(*mem), memory, 8u<<20));
    std::vector<ox::opc::Part> parts(same ? 1 : n);
    std::mt19937 rng(42);
    std::vector<Bytef> plain(2u<<20), packed(compressBound(plain.size()));
    unsigned ordinal = 0;
    for (auto& p : parts) {
        for (auto& b : plain) b = rng() % 16;
        z_stream z{};
        CHECK(deflateInit2(&z,1,Z_DEFLATED,-MAX_WBITS,8,Z_DEFAULT_STRATEGY)==Z_OK);
        z.next_in = plain.data(); z.avail_in = plain.size();
        z.next_out = packed.data(); z.avail_out = packed.size();
        CHECK(deflate(&z,Z_FINISH)==Z_STREAM_END);
        CHECK(deflateEnd(&z)==Z_OK);
        auto frame = store.intern(std::as_bytes(std::span(packed.data(),z.total_out)));
        CHECK(frame);
        p.content = ox::opc::RawCompressed{*frame,unsigned(plain.size()),
            unsigned(crc32(0,plain.data(),plain.size())),8,cache,++ordinal};
    }
    Samples reads, locks;
    inflates = peak = 0;
    constexpr int rounds = 12;
    for (int i=0; i<rounds; ++i) {
        cache.get()->plain = {};
        cache.get()->ordinal = 0;
        std::barrier start(n);
        Samples times(n), waits(n);
        std::vector<ox::Blob> live(n);
        std::vector<std::thread> group;
        for (int j=0; j<n; ++j) group.emplace_back([&,j] {
            blobs = &store;
            start.arrive_and_wait();
            auto t = Clock::now();
            auto r = parts[same ? 0 : j].materialize(store);
            times[j] = us(t);
            waits[j] = waited;
            blobs = nullptr;
            CHECK(r && r->bytes().size()==plain.size());
            live[j] = std::move(*r);
        });
        for (auto& thread : group) thread.join();
        reads.insert(reads.end(),times.begin(),times.end());
        locks.insert(locks.end(),waits.begin(),waits.end());
        CHECK(!memory.used(ox::Budget::decompress));
    }
    CHECK(inflates >= rounds && (same || inflates == size_t(n * rounds)));
    std::printf("%s n=%d inflates=%zu/%d peak=%zu",same?"same":"spread",n,inflates.load(),rounds,peak.load());
    report("read",reads); report("shard",locks);
    std::puts("");
}

static void throughput(bool cpu) {
    ox::Limits limits;
    limits.fill(256u<<20);
    ox::Environment env(limits);
    constexpr auto xml = R"(<p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld><p:spTree><p:sp><p:nvSpPr><p:cNvPr id="2" name="Title"/></p:nvSpPr></p:sp></p:spTree></p:cSld></p:sld>)";
    openxml_cmd_sheet_clear_range_t request{};
    request.range = sv("A1:C100");
    Samples deck, captures;
    for (int i=0; i<7; ++i) {
        auto t = batch_time_us(cpu);
        for (int j=0; j<10000; ++j) {
            ox::SlabArena arena(env.memory,ox::Budget::staging);
            ox::deck_detail::SlideShapeTree tree(env);
            CHECK(ox::deck_detail::parse_slide_shape_tree(env,arena,xml,tree,{}));
            CHECK(tree.nodes.size()==1);
        }
        deck.push_back((batch_time_us(cpu) - t) / 10000);
        t = batch_time_us(cpu);
        for (int j=0; j<500000; ++j) {
            ox::abi::RecordedCommand cmd(env.memory);
            CHECK(cmd.capture(OPENXML_OP_SHEET_CELLS_CLEAR_RANGE,request));
        }
        captures.push_back((batch_time_us(cpu) - t) / 500000);
    }
    report("deck",deck); report("capture",captures);
    std::puts("");
}

int main(int argc, char** argv) {
    CHECK(argc == 2);
    if (std::string_view(argv[1]) == "--cpu-throughput") {
        throughput(true);
        return 0;
    }
    CHECK(!std::filesystem::exists(argv[1]));
    openxml_env_t* env{};
    CHECK(!openxml_env_create(nullptr,&env));
    throughput(false);
    stream(env,argv[1]);
    CHECK(!openxml_env_destroy(env));
    for (int n : {1,8,32}) for (bool same : {true,false}) cold(n,same);
}
