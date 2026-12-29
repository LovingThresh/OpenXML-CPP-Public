#include <openxml/c/openxml_abi.h>
#include "HandleProbe.hpp"

#include <algorithm>
#include <atomic>
#include <barrier>
#include <chrono>
#include <cstdio>
#include <numeric>
#include <string>
#include <thread>
#include <vector>

namespace {
namespace probe = ox::abi::probe;
using Clock = std::chrono::steady_clock;
using Ns = std::chrono::nanoseconds;
constexpr size_t rounds = 1024;

struct Samples {
    std::vector<int64_t> latency, waits;
    Samples() {
        latency.reserve(rounds);
        waits.reserve(rounds);
    }
    void record(Clock::time_point start) {
        latency.push_back(std::chrono::duration_cast<Ns>(Clock::now() - start).count());
        waits.push_back(probe::wait_ns);
    }
    void print(const char* role) {
        auto p99 = [](auto& values) {
            std::sort(values.begin(), values.end());
            return static_cast<long long>(values[(values.size() * 99 + 99) / 100 - 1]);
        };
        const auto sum = std::accumulate(waits.begin(), waits.end(), 0LL);
        std::printf(" %s_wait_total_ns=%lld %s_wait_p99_ns=%lld %s_p99_ns=%lld",
                    role, sum, role, p99(waits), role, p99(latency));
    }
};

bool run(bool same, size_t bytes) {
    openxml_env_t* env{};
    openxml_doc_t* doc{};
    const auto flat = std::string(
        R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage">)"
        R"(<pkg:part pkg:name="/_rels/.rels" pkg:contentType="application/vnd.openxmlformats-package.relationships+xml"><pkg:xmlData>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships></pkg:xmlData></pkg:part>)"
        R"(<pkg:part pkg:name="/word/document.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"><pkg:xmlData>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>)") +
        std::string(bytes, 'x') +
        "</w:t></w:r></w:p></w:body></w:document></pkg:xmlData></pkg:part></pkg:package>";
    if (openxml_env_create(nullptr, &env) ||
        openxml_doc_open_flat(env, flat.data(), flat.size(), OPENXML_SESSION_PACKAGE, nullptr, &doc)) return false;

    // Choose actual bucket identities using the production lookup. Allocate
    // before timing and revoke newest first to bound linked-list search cost.
    const void* target = nullptr;
    std::vector<openxml_view_t*> victims;
    openxml_view_t* reader{};
    for (;;) {
        openxml_view_t* view{};
        openxml_borrow_t borrow{};
        if (openxml_view_acquire(doc, &view) || openxml_view_borrow(view, &borrow)) return false;
        if (!target) target = probe::bucket;
        if (victims.size() < rounds) {
            if (probe::bucket == target) {
                victims.push_back(view);
                continue;
            }
        } else if ((probe::bucket == target) == same) {
            reader = view;
            break;
        }
        openxml_view_release(view);
    }
    openxml_doc_release(doc);
    openxml_cmd_package_read_part_xml_t req{};
    req.hdr.struct_size = sizeof(req);
    req.part_uri.ptr = "word/document.xml";
    req.part_uri.byte_len = sizeof("word/document.xml") - 1;
    Samples reads, releases;
    std::atomic_bool ok{true};
    std::barrier<> step(2);
    std::thread writer([&] {
        for (size_t i = rounds; i > 0; --i) {
            step.arrive_and_wait();
            const auto start = Clock::now();
            openxml_view_release(victims[i - 1]);
            releases.record(start);
            if (probe::bucket != target) ok = false;
        }
    });
    const auto start = Clock::now();
    for (size_t i = 0; i < rounds; ++i) {
        openxml_result_t* result{};
        step.arrive_and_wait();
        const auto begin = Clock::now();
        const int code = openxml_view_exec(reader, OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, &req, &result, nullptr);
        reads.record(begin);
        if (code || !result || (probe::bucket == target) != same) ok = false;
        if (result) openxml_result_release(result);
    }
    writer.join();
    const double seconds = std::chrono::duration<double>(Clock::now() - start).count();
    openxml_view_release(reader);
    bool zero = true;
    for (uint32_t account = 0; account < 7; ++account) {
        uint64_t used{}, limit{};
        if (openxml_env_budget(env, account, &used, &limit) || used) zero = false;
    }
    std::printf("buckets=%s bytes=%zu pairs=%zu paired_ops_per_s=%.1f",
                same ? "same" : "different", bytes, rounds, (2.0 * rounds) / seconds);
    reads.print("query");
    releases.print("release");
    std::printf(" budgets_zero=%d\n", int(zero));
    return !openxml_env_destroy(env) && zero && ok;
}
} // namespace

int main() {
    for (auto bytes : {64u, 32768u})
        for (bool same : {true, false})
            if (!run(same, bytes)) return 1;
    return 0;
}
