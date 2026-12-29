#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#elif defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#endif

namespace ox::bench {

struct MemSnapshot {
    uint64_t working_set_bytes = 0;
    uint64_t peak_working_set_bytes = 0;
    uint64_t private_bytes = 0;
};

inline auto query_memory() noexcept -> MemSnapshot {
    MemSnapshot m{};
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    pmc.cb = sizeof(pmc);
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
        m.working_set_bytes = static_cast<uint64_t>(pmc.WorkingSetSize);
        m.peak_working_set_bytes = static_cast<uint64_t>(pmc.PeakWorkingSetSize);
        m.private_bytes = static_cast<uint64_t>(pmc.PrivateUsage);
    }
#elif defined(__unix__) || defined(__APPLE__)
    rusage usage{};
    if (!getrusage(RUSAGE_SELF, &usage)) {
        m.peak_working_set_bytes = static_cast<uint64_t>(usage.ru_maxrss);
#ifndef __APPLE__
        m.peak_working_set_bytes *= 1024;
#endif
    }
#endif
    return m;
}

inline volatile uint64_t g_sink = 0;

template <class T>
inline void do_not_optimize(T value) noexcept {
    g_sink = g_sink ^ static_cast<uint64_t>(value);
}

struct IterationStats {
    uint64_t bytes = 0;
    uint64_t items = 0;
    uint64_t alloc_ops = 0;
    uint64_t peak_budget_bytes = 0;
    bool ok = true;
};

struct Result {
    std::string name;
    std::string group;
    int reps = 0;
    int warmup = 0;
    double min_us = 0.0;
    double median_us = 0.0;
    double p95_us = 0.0;
    double mean_us = 0.0;
    double stddev_us = 0.0;
    double cv_pct = 0.0;
    double mb_per_sec = 0.0;
    double items_per_sec = 0.0;
    uint64_t bytes_per_op = 0;
    uint64_t items_per_op = 0;
    uint64_t alloc_ops = 0;
    uint64_t peak_budget_bytes = 0;
    MemSnapshot mem{};
    bool ok = true;
};

struct Config {
    int reps = 7;
    int warmup = 2;
    std::string filter;
    std::string json_path;
};

inline auto parse_config(int argc, char** argv) noexcept -> Config {
    Config cfg{};
    for (int i = 1; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "--reps" && i + 1 < argc) {
            cfg.reps = std::max(1, std::atoi(argv[++i]));
        } else if (arg == "--warmup" && i + 1 < argc) {
            cfg.warmup = std::max(0, std::atoi(argv[++i]));
        } else if (arg == "--filter" && i + 1 < argc) {
            cfg.filter = argv[++i];
        } else if (arg == "--json" && i + 1 < argc) {
            cfg.json_path = argv[++i];
        }
    }
    return cfg;
}

inline auto record_samples(const Config& cfg, std::string_view group, std::string_view name,
                           std::vector<double>& samples, IterationStats last, uint64_t max_budget,
                           std::vector<Result>& out) -> bool {
    std::sort(samples.begin(), samples.end());
    double sum = 0.0;
    for (double v : samples) sum += v;
    const double mean = sum / static_cast<double>(samples.size());
    double var = 0.0;
    for (double v : samples) {
        const double d = v - mean;
        var += d * d;
    }
    const double stddev = samples.size() > 1 ? std::sqrt(var / static_cast<double>(samples.size() - 1)) : 0.0;
    const auto mid = samples.size() / 2;
    const double median = (samples[mid] + samples[(samples.size() - 1) / 2]) / 2;
    const size_t p95_idx = std::min(samples.size() - 1, static_cast<size_t>(std::ceil(0.95 * static_cast<double>(samples.size())) - 1.0));
    const double p95 = samples[p95_idx];
    const double cv = mean > 0.0 ? (stddev / mean) * 100.0 : 0.0;
    const double sec = median / 1e6;

    Result r{};
    r.name = std::string(name);
    r.group = std::string(group);
    r.reps = cfg.reps;
    r.warmup = cfg.warmup;
    r.min_us = samples.front();
    r.median_us = median;
    r.p95_us = p95;
    r.mean_us = mean;
    r.stddev_us = stddev;
    r.cv_pct = cv;
    r.bytes_per_op = last.bytes;
    r.items_per_op = last.items;
    r.alloc_ops = last.alloc_ops;
    r.peak_budget_bytes = max_budget;
    r.mb_per_sec = (sec > 0.0 && last.bytes > 0) ? (static_cast<double>(last.bytes) / (1024.0 * 1024.0)) / sec : 0.0;
    r.items_per_sec = (sec > 0.0 && last.items > 0) ? static_cast<double>(last.items) / sec : 0.0;
    r.mem = query_memory();
    out.push_back(r);

    std::printf("%-34s median=%10.2f us  p95=%10.2f us  cv=%5.1f%%  %8.2f MiB/s  %12.0f items/s\n",
                r.name.c_str(), r.median_us, r.p95_us, r.cv_pct, r.mb_per_sec, r.items_per_sec);
    std::fflush(stdout);
    return true;
}

template <class Fn>
inline auto run_case(const Config& cfg, std::string_view group, std::string_view name, Fn&& fn,
                     std::vector<Result>& out) -> bool {
    if (!cfg.filter.empty() && name.find(cfg.filter) == std::string_view::npos) {
        return true;
    }
    for (int i = 0; i < cfg.warmup; ++i) {
        IterationStats s = fn();
        if (!s.ok) {
            std::fprintf(stderr, "BENCH FAIL (warmup): %.*s\n", static_cast<int>(name.size()), name.data());
            return false;
        }
    }
    std::vector<double> samples;
    samples.reserve(static_cast<size_t>(cfg.reps));
    IterationStats last{};
    uint64_t max_budget = 0;
    for (int i = 0; i < cfg.reps; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        IterationStats s = fn();
        const auto t1 = std::chrono::steady_clock::now();
        if (!s.ok) {
            std::fprintf(stderr, "BENCH FAIL (rep %d): %.*s\n", i, static_cast<int>(name.size()), name.data());
            return false;
        }
        const double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
        samples.push_back(us);
        last = s;
        if (s.peak_budget_bytes > max_budget) {
            max_budget = s.peak_budget_bytes;
        }
    }
    return record_samples(cfg, group, name, samples, last, max_budget, out);
}

inline auto write_json(const std::string& path, const std::vector<Result>& results) -> bool {
    if (path.empty()) return true;
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::fprintf(stderr, "Failed to open JSON output: %s\n", path.c_str());
        return false;
    }
    std::fprintf(f, "[\n");
    for (size_t i = 0; i < results.size(); ++i) {
        const auto& r = results[i];
        std::fprintf(f,
                     "  {\n"
                     "    \"name\": \"%s\",\n"
                     "    \"group\": \"%s\",\n"
                     "    \"reps\": %d,\n"
                     "    \"warmup\": %d,\n"
                     "    \"min_us\": %.3f,\n"
                     "    \"median_us\": %.3f,\n"
                     "    \"p95_us\": %.3f,\n"
                     "    \"mean_us\": %.3f,\n"
                     "    \"stddev_us\": %.3f,\n"
                     "    \"cv_pct\": %.3f,\n"
                     "    \"mb_per_sec\": %.3f,\n"
                     "    \"items_per_sec\": %.3f,\n"
                     "    \"bytes_per_op\": %llu,\n"
                     "    \"items_per_op\": %llu,\n"
                     "    \"alloc_ops\": %llu,\n"
                     "    \"peak_budget_bytes\": %llu,\n"
                     "    \"working_set_bytes\": %llu,\n"
                     "    \"peak_working_set_bytes\": %llu,\n"
                     "    \"private_bytes\": %llu,\n"
                     "    \"ok\": %s\n"
                     "  }%s\n",
                     r.name.c_str(), r.group.c_str(), r.reps, r.warmup,
                     r.min_us, r.median_us, r.p95_us, r.mean_us, r.stddev_us, r.cv_pct,
                     r.mb_per_sec, r.items_per_sec,
                     static_cast<unsigned long long>(r.bytes_per_op),
                     static_cast<unsigned long long>(r.items_per_op),
                     static_cast<unsigned long long>(r.alloc_ops),
                     static_cast<unsigned long long>(r.peak_budget_bytes),
                     static_cast<unsigned long long>(r.mem.working_set_bytes),
                     static_cast<unsigned long long>(r.mem.peak_working_set_bytes),
                     static_cast<unsigned long long>(r.mem.private_bytes),
                     r.ok ? "true" : "false",
                     i + 1 < results.size() ? "," : "");
    }
    std::fprintf(f, "]\n");
    std::fclose(f);
    return true;
}

}  // namespace ox::bench
