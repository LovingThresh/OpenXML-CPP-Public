#include "BenchHarness.hpp"
#include "ox/Package.hpp"

#include <zlib.h>
#include <array>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

using ox::bench::IterationStats;
using ox::bench::do_not_optimize;

auto xorshift64(uint64_t& state) noexcept -> uint64_t {
    uint64_t x = state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    return state = x;
}

auto make_sheet_xml(size_t target_bytes, size_t seed = 0) -> std::string {
    std::string xml;
    xml.reserve(target_bytes + 4096);
    xml += R"(<?xml version="1.0" encoding="UTF-8"?>)";
    xml += R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)";
    uint64_t rng = 0x9E3779B97F4A7C15ULL ^ (static_cast<uint64_t>(seed) * 0xBF58476D1CE4E5B9ULL);
    char buf[256];
    unsigned row = 1;
    while (xml.size() < target_bytes) {
        const uint64_t v1 = xorshift64(rng) % 100000000ULL;
        const uint64_t v2 = xorshift64(rng) & 0xFFFFFFFFULL;
        const uint64_t v3 = xorshift64(rng) % 1000000ULL;
        const int n = std::snprintf(
            buf, sizeof(buf),
            R"(<row r="%u"><c r="A%u"><v>%llu</v></c><c r="B%u" t="inlineStr"><is><t>k_%08llx_%u</t></is></c><c r="C%u"><v>%llu.25</v></c><c r="D%u" t="b"><v>%u</v></c></row>)",
            row, row, static_cast<unsigned long long>(v1),
            row, static_cast<unsigned long long>(v2), row,
            row, static_cast<unsigned long long>(v3),
            row, static_cast<unsigned>(v3 & 1u));
        if (n > 0) xml.append(buf, static_cast<size_t>(n));
        ++row;
    }
    xml += "</sheetData></worksheet>";
    return xml;
}

auto make_opaque_xml(size_t target_bytes) -> std::string {
    std::string xml;
    xml.reserve(target_bytes + 1024);
    xml += R"(<f:ext xmlns:f="urn:example:future" ver="2">)";
    uint64_t rng = 0xD1B54A32D192ED03ULL;
    char buf[128];
    unsigned idx = 0;
    while (xml.size() < target_bytes) {
        const uint64_t v = xorshift64(rng);
        const int n = std::snprintf(buf, sizeof(buf), R"(<f:item id="%u" h="%016llx">v%u</f:item>)",
                                    idx++, static_cast<unsigned long long>(v), static_cast<unsigned>(v % 997));
        if (n > 0) xml.append(buf, static_cast<size_t>(n));
    }
    xml += "</f:ext>";
    return xml;
}

void push_u16(std::vector<std::byte>& out, uint16_t v) {
    out.push_back(static_cast<std::byte>(v & 0xFF));
    out.push_back(static_cast<std::byte>((v >> 8) & 0xFF));
}
void push_u32(std::vector<std::byte>& out, uint32_t v) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::byte>((v >> (i * 8)) & 0xFF));
}
void push_bytes(std::vector<std::byte>& out, const void* ptr, size_t n) {
    const auto* p = static_cast<const std::byte*>(ptr);
    out.insert(out.end(), p, p + n);
}

struct ZipInput {
    std::string name;
    std::string payload;
    bool deflate = true;
};

auto build_zip(const std::vector<ZipInput>& parts) -> std::vector<std::byte> {
    struct CdRecord {
        std::string name;
        uint32_t local_off, crc, comp_size, plain_size;
        uint16_t method;
    };
    std::vector<std::byte> out;
    std::vector<CdRecord> records;
    records.reserve(parts.size());

    for (const auto& part : parts) {
        const uint32_t plain = static_cast<uint32_t>(part.payload.size());
        const uint32_t crc = static_cast<uint32_t>(crc32(0, reinterpret_cast<const Bytef*>(part.payload.data()), plain));
        std::vector<std::byte> comp;
        uint16_t method = 0;
        const void* data_ptr = part.payload.data();
        uint32_t comp_size = plain;

        if (part.deflate) {
            method = 8;
            comp.resize(compressBound(plain) + 64);
            z_stream z{};
            deflateInit2(&z, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
            z.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(part.payload.data()));
            z.avail_in = plain;
            z.next_out = reinterpret_cast<Bytef*>(comp.data());
            z.avail_out = static_cast<uInt>(comp.size());
            deflate(&z, Z_FINISH);
            comp_size = static_cast<uint32_t>(z.total_out);
            deflateEnd(&z);
            data_ptr = comp.data();
        }

        const uint32_t local_off = static_cast<uint32_t>(out.size());
        push_u32(out, 0x04034b50u);
        push_u16(out, 20);
        push_u16(out, 0);
        push_u16(out, method);
        push_u16(out, 0);
        push_u16(out, 0x2821);
        push_u32(out, crc);
        push_u32(out, comp_size);
        push_u32(out, plain);
        push_u16(out, static_cast<uint16_t>(part.name.size()));
        push_u16(out, 0);
        push_bytes(out, part.name.data(), part.name.size());
        push_bytes(out, data_ptr, comp_size);
        records.push_back({part.name, local_off, crc, comp_size, plain, method});
    }

    const uint32_t cd_off = static_cast<uint32_t>(out.size());
    for (const auto& r : records) {
        push_u32(out, 0x02014b50u);
        push_u16(out, 20);
        push_u16(out, 20);
        push_u16(out, 0);
        push_u16(out, r.method);
        push_u16(out, 0);
        push_u16(out, 0x2821);
        push_u32(out, r.crc);
        push_u32(out, r.comp_size);
        push_u32(out, r.plain_size);
        push_u16(out, static_cast<uint16_t>(r.name.size()));
        push_u16(out, 0);
        push_u16(out, 0);
        push_u16(out, 0);
        push_u16(out, 0);
        push_u32(out, 0);
        push_u32(out, r.local_off);
        push_bytes(out, r.name.data(), r.name.size());
    }
    const uint32_t cd_size = static_cast<uint32_t>(out.size()) - cd_off;
    push_u32(out, 0x06054b50u);
    push_u16(out, 0);
    push_u16(out, 0);
    push_u16(out, static_cast<uint16_t>(records.size()));
    push_u16(out, static_cast<uint16_t>(records.size()));
    push_u32(out, cd_size);
    push_u32(out, cd_off);
    push_u16(out, 0);
    return out;
}

}  // namespace

int main(int argc, char** argv) {
    const auto cfg = ox::bench::parse_config(argc, argv);
    std::vector<ox::bench::Result> results;
    ox::Limits mem_limits;
    mem_limits.fill(256u << 20);

    bool ok = true;
    if (cfg.filter.empty() || cfg.filter.starts_with("parts_")) {
        ox::EnvAllocator alloc(mem_limits);
        ox::BlobStore store(alloc);
        auto type = store.copy("application/xml");
        if (!type) return 1;
        ox::opc::Parts parts(store);
        std::vector<std::string> names;
        for (unsigned count : {500u, 1000u, 2000u}) {
            while (names.size() < count) {
                names.push_back("xl/worksheets/sheet" + std::to_string(names.size()+1) + ".xml");
                if (!parts.add(names.back(), *type, ox::opc::RawBytes{})) return 1;
            }
            ok &= ox::bench::run_case(cfg, "opc", "parts_find_" + std::to_string(count), [&]() -> IterationStats {
                auto before = alloc.allocations();
                for (size_t j = 0; j < 100000; ++j) {
                    const auto i = (j * 787) % count;
                    auto result = parts.find(names[i]);
                    if (!result || *result != i) return {.ok = false};
                }
                return {.items = 100000, .alloc_ops = alloc.allocations() - before};
            }, results);
        }

        ox::opc::Parts sheets(store);
        size_t total = 0;
        for (size_t i = 0; i < 50; ++i) {
            auto xml = store.copy(make_sheet_xml(256u << 10, i), ox::Budget::private_chunks);
            if (!xml || !sheets.add(names[i], *type, ox::opc::RawBytes{*xml}) ||
                !sheets.replace(i, ox::opc::RawBytes{*xml})) return 1;
            total += xml->bytes().size();
        }
        for (bool serial : {true, false}) {
            ox::opc::set_parallel_spawn_fail_after_for_test(serial ? 0 : -1);
            ok &= ox::bench::run_case(cfg, "opc", serial ? "parts_save_serial_50" : "parts_save_dirty_50",
                [&]() -> IterationStats {
                    auto before = alloc.allocations();
                    auto bytes = sheets.save_zip();
                    if (!bytes || bytes->bytes().size() >= total) return {.ok = false};
                    do_not_optimize(bytes->bytes().size());
                    return {.bytes = total, .items = 50, .alloc_ops = alloc.allocations() - before};
                }, results);
        }
        ox::opc::set_parallel_spawn_fail_after_for_test(-1);
        auto zip = sheets.save_zip();
        if (!zip || !ox::opc::validate_package(alloc, zip->bytes())) return 1;
        if (!cfg.filter.empty()) return ok && ox::bench::write_json(cfg.json_path, results) ? 0 : 1;
    }

    // Pre-build deterministic payloads outside timing loops.
    const std::string sheet_16mb = make_sheet_xml(16u << 20);
    const std::string opaque_4mb = make_opaque_xml(4u << 20);

    std::vector<ZipInput> zip_parts;
    size_t zip_plain_bytes = 0;
    for (int i = 1; i <= 4; ++i) {
        std::string xml = make_sheet_xml(4u << 20);
        zip_plain_bytes += xml.size();
        zip_parts.push_back({"xl/worksheets/sheet" + std::to_string(i) + ".xml", std::move(xml), true});
    }
    std::string media(2u << 20, '\0');
    uint64_t rng = 0x123456789ABCDEF0ULL;
    for (size_t i = 0; i < media.size(); ++i) media[i] = static_cast<char>(xorshift64(rng) & 0xFF);
    zip_plain_bytes += media.size();
    zip_parts.push_back({"xl/media/blob.bin", std::move(media), false});
    const std::vector<std::byte> zip_16mb = build_zip(zip_parts);
    zip_parts.clear();

    std::printf("bench_opc: sheet=%zu B, opaque=%zu B, zip=%zu B (plain=%zu B)\n",
                sheet_16mb.size(), opaque_4mb.size(), zip_16mb.size(), zip_plain_bytes);

    ok &= ox::bench::run_case(cfg, "opc", "alloc_churn_100k", [&]() -> IterationStats {
        ox::EnvAllocator alloc(mem_limits);
        constexpr uint64_t N = 100000;
        std::array<std::pair<void*, size_t>, 16> ring{};
        uint64_t peak = 0;
        for (uint64_t i = 0; i < N; ++i) {
            const size_t slot = static_cast<size_t>(i & 15u);
            if (ring[slot].first) {
                alloc.release(ox::Budget::staging, ring[slot].first, ring[slot].second);
            }
            const size_t sz = 64u + static_cast<size_t>((i * 37u) % 193u);
            auto p = alloc.allocate(ox::Budget::staging, sz);
            if (!p) return {.ok = false};
            ring[slot] = {*p, sz};
            const uint64_t u = alloc.used(ox::Budget::staging);
            if (u > peak) peak = u;
            do_not_optimize(reinterpret_cast<uintptr_t>(*p));
        }
        for (auto& [p, sz] : ring) {
            if (p) alloc.release(ox::Budget::staging, p, sz);
        }
        return {.bytes = 0, .items = N, .alloc_ops = N * 2, .peak_budget_bytes = peak, .ok = true};
    }, results);

    ok &= ox::bench::run_case(cfg, "opc", "arena_bump_1m", [&]() -> IterationStats {
        ox::EnvAllocator alloc(mem_limits);
        ox::Arena arena(alloc, ox::Budget::staging);
        if (!arena.reserve(1u << 20)) return {.ok = false};
        constexpr uint64_t N = 1000000;
        for (uint64_t i = 0; i < N; ++i) {
            if ((i & 4095u) == 0) arena.reset();
            auto p = arena.take(64, 8);
            if (!p) return {.ok = false};
            do_not_optimize(reinterpret_cast<uintptr_t>(*p));
        }
        return {.bytes = N * 64, .items = N, .alloc_ops = 1, .peak_budget_bytes = 1u << 20, .ok = true};
    }, results);

    ok &= ox::bench::run_case(cfg, "opc", "vec_push_char_4mb", [&]() -> IterationStats {
        ox::EnvAllocator alloc(mem_limits);
        ox::Vec<char> vec(alloc, ox::Budget::staging);
        constexpr size_t N = 4u << 20;
        for (size_t i = 0; i < N; ++i) {
            if (!vec.push(static_cast<char>('a' + (i % 26)))) return {.ok = false};
        }
        do_not_optimize(static_cast<uint64_t>(vec[N - 1]));
        return {.bytes = N, .items = N, .alloc_ops = 23, .peak_budget_bytes = N, .ok = true};
    }, results);

    ok &= ox::bench::run_case(cfg, "opc", "flatmap_insert_2k", [&]() -> IterationStats {
        ox::EnvAllocator alloc(mem_limits);
        ox::FlatMap<uint32_t, uint64_t> map(alloc, ox::Budget::private_chunks);
        uint64_t s = 0xCAFEBABE12345678ULL;
        constexpr uint64_t N = 2000;
        for (uint64_t i = 0; i < N; ++i) {
            const uint32_t key = static_cast<uint32_t>(xorshift64(s));
            auto r = map.insert(key, i);
            if (!r) return {.ok = false};
            do_not_optimize(*r ? 1u : 0u);
        }
        return {.bytes = N * 16, .items = N, .alloc_ops = 0, .peak_budget_bytes = alloc.used(ox::Budget::private_chunks), .ok = true};
    }, results);

    ox::EnvAllocator lookup_alloc(mem_limits);
    ox::FlatMap<uint32_t, uint64_t> lookup_map(lookup_alloc, ox::Budget::private_chunks);
    std::vector<uint32_t> lookup_keys;
    {
        uint64_t s = 0x0F0E0D0C0B0A0908ULL;
        for (uint64_t i = 0; i < 2000; ++i) {
            const uint32_t k = static_cast<uint32_t>(xorshift64(s));
            lookup_keys.push_back(k);
            (void)lookup_map.insert(k, i);
        }
    }
    ok &= ox::bench::run_case(cfg, "opc", "flatmap_lookup_100k", [&]() -> IterationStats {
        constexpr uint64_t N = 100000;
        uint64_t sum = 0;
        for (uint64_t i = 0; i < N; ++i) {
            if (const auto* v = lookup_map.find(lookup_keys[i % lookup_keys.size()])) sum += *v;
        }
        do_not_optimize(sum);
        return {.bytes = 0, .items = N, .alloc_ops = 0, .peak_budget_bytes = 0, .ok = true};
    }, results);

    ok &= ox::bench::run_case(cfg, "opc", "xmlpull_parse_16mb_sheet", [&]() -> IterationStats {
        ox::EnvAllocator alloc(mem_limits);
        ox::opc::XmlPull pull;
        if (!pull.open(alloc, sheet_16mb)) return {.ok = false};
        const auto before = alloc.allocations();
        uint64_t events = 0;
        for (;;) {
            auto e = pull.next();
            if (!e) return {.ok = false};
            if (e->kind == ox::opc::Event::Kind::Finished) break;
            ++events;
        }
        do_not_optimize(events);
        return {.bytes = sheet_16mb.size(), .items = events, .alloc_ops = alloc.allocations() - before,
                .peak_budget_bytes = alloc.used(ox::Budget::decompress), .ok = true};
    }, results);

    ok &= ox::bench::run_case(cfg, "opc", "xmlpull_opaque_4mb", [&]() -> IterationStats {
        ox::EnvAllocator alloc(mem_limits);
        ox::opc::XmlPull pull;
        if (!pull.open(alloc, opaque_4mb)) return {.ok = false};
        auto start = pull.next();
        if (!start || start->kind != ox::opc::Event::Kind::Start) return {.ok = false};
        auto captured = pull.opaque(*start);
        if (!captured || captured->bytes.size() != opaque_4mb.size()) return {.ok = false};
        do_not_optimize(captured->bytes.size());
        return {.bytes = opaque_4mb.size(), .items = 1, .alloc_ops = 0,
                .peak_budget_bytes = alloc.used(ox::Budget::decompress), .ok = true};
    }, results);

    ok &= ox::bench::run_case(cfg, "opc", "opc_validate_zip_16mb_deflate", [&]() -> IterationStats {
        ox::EnvAllocator alloc(mem_limits);
        auto span = std::span<const std::byte>(zip_16mb.data(), zip_16mb.size());
        auto r = ox::opc::validate_package(alloc, span);
        if (!r) return {.ok = false};
        do_not_optimize(zip_16mb.size());
        return {.bytes = zip_plain_bytes, .items = 5, .alloc_ops = 0,
                .peak_budget_bytes = alloc.used(ox::Budget::staging), .ok = true};
    }, results);

    ok &= ox::bench::run_case(cfg, "opc", "vec_append_bulk_4mb", [&]() -> IterationStats {
        ox::EnvAllocator alloc(mem_limits);
        ox::Vec<char> vec(alloc, ox::Budget::staging);
        constexpr size_t N = 4u << 20;
        constexpr size_t kChunk = 64;
        const char chunk[kChunk + 1] = "abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_-";
        if (!vec.reserve(N)) return {.ok = false};
        for (size_t i = 0; i < N; i += kChunk) {
            if (!vec.append(chunk, kChunk)) return {.ok = false};
        }
        do_not_optimize(static_cast<uint64_t>(vec[N - 1]));
        return {.bytes = N, .items = N / kChunk, .alloc_ops = 1, .peak_budget_bytes = N, .ok = true};
    }, results);

    ok &= ox::bench::run_case(cfg, "opc", "slab_arena_churn_100k", [&]() -> IterationStats {
        ox::EnvAllocator alloc(mem_limits);
        ox::SlabArena arena(alloc, ox::Budget::staging);
        constexpr uint64_t N = 100000;
        for (uint64_t i = 0; i < N; ++i) {
            if ((i & 4095u) == 0) arena.reset();
            const size_t sz = 64u + static_cast<size_t>((i * 37u) % 193u);
            auto p = arena.take(sz, 8);
            if (!p) return {.ok = false};
            do_not_optimize(reinterpret_cast<uintptr_t>(*p));
        }
        return {.bytes = 0, .items = N, .alloc_ops = 0,
                .peak_budget_bytes = alloc.used(ox::Budget::staging), .ok = true};
    }, results);

    ok &= ox::bench::run_case(cfg, "opc", "hashmap_insert_2k", [&]() -> IterationStats {
        ox::EnvAllocator alloc(mem_limits);
        ox::HashMap<uint32_t, uint64_t> map(alloc, ox::Budget::private_chunks);
        uint64_t s = 0xCAFEBABE12345678ULL;
        constexpr uint64_t N = 2000;
        for (uint64_t i = 0; i < N; ++i) {
            const uint32_t key = static_cast<uint32_t>(xorshift64(s));
            auto r = map.insert(key, i);
            if (!r) return {.ok = false};
            do_not_optimize(*r ? 1u : 0u);
        }
        return {.bytes = N * 16, .items = N, .alloc_ops = 0,
                .peak_budget_bytes = alloc.used(ox::Budget::private_chunks), .ok = true};
    }, results);

    ox::EnvAllocator hm_lookup_alloc(mem_limits);
    ox::HashMap<uint32_t, uint64_t> hm_lookup_map(hm_lookup_alloc, ox::Budget::private_chunks);
    for (uint64_t i = 0; i < lookup_keys.size(); ++i) (void)hm_lookup_map.insert(lookup_keys[i], i);
    ok &= ox::bench::run_case(cfg, "opc", "hashmap_lookup_100k", [&]() -> IterationStats {
        constexpr uint64_t N = 100000;
        uint64_t sum = 0;
        for (uint64_t i = 0; i < N; ++i) {
            if (const auto* v = hm_lookup_map.find(lookup_keys[i % lookup_keys.size()])) sum += *v;
        }
        do_not_optimize(sum);
        return {.bytes = 0, .items = N, .alloc_ops = 0, .peak_budget_bytes = 0, .ok = true};
    }, results);

    if (!ox::bench::write_json(cfg.json_path, results)) return 2;
    return ok ? 0 : 1;
}
