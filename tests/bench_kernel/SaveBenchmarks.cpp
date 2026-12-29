#include "BenchHarness.hpp"
#include "PackageStress.hpp"
#include <openxml/fluent/Environment.hpp>

#include <fstream>
#include <memory>

namespace {
using Clock = std::chrono::steady_clock;
using namespace ox::bench;

auto read_file(const char* path) -> std::string {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    const auto size = static_cast<std::streamsize>(in.tellg());
    if (size <= 0 || size > (256 << 20)) return {};
    std::string data(static_cast<size_t>(size), '\0');
    in.seekg(0);
    if (!in.read(data.data(), size)) return {};
    return data;
}

struct StageTimings {
    double read_us = 0.0;
    double open_us = 0.0;
    double edit_us = 0.0;
    double prepare_us = 0.0;
    double save_zip_us = 0.0;
    double write_us = 0.0;
    uint64_t input_bytes = 0;
    uint64_t output_bytes = 0;
};

auto edit_part(openxml_doc_t* doc, std::string_view part_uri, std::string_view xml,
               double& edit_us, double& prepare_us) -> bool {
    const auto t0 = Clock::now();
    openxml_tx_t* handle{};
    if (openxml_tx_begin(doc, nullptr, &handle)) return false;
    std::unique_ptr<openxml_tx_t, decltype(&openxml_tx_release)> tx(handle, openxml_tx_release);
    openxml_str_t uri{part_uri.data(), static_cast<uint32_t>(part_uri.size()), 0};
    openxml_str_t value{xml.data(), static_cast<uint32_t>(xml.size()), 0};
    if (openxml_tx_write_xml(handle, &uri, &value, nullptr)) return false;
    const auto t1 = Clock::now();
    uint64_t candidate{};
    if (openxml_tx_prepare(handle, &candidate, nullptr) || openxml_tx_publish(handle, candidate)) {
        return false;
    }
    const auto t2 = Clock::now();
    edit_us = std::chrono::duration<double, std::micro>(t1 - t0).count();
    prepare_us = std::chrono::duration<double, std::micro>(t2 - t1).count();
    return true;
}

auto check_baseline_clean(openxml_env_t* env, const char* input) -> bool {
    const auto data = read_file(input);
    if (data.empty()) return false;
    openxml_doc_t* doc{};
    if (openxml_doc_open_zip(env, data.data(), data.size(), nullptr, &doc)) return false;
    openxml::fluent::Document root(doc, openxml_doc_release);
    openxml_validation_report_t report{};
    if (openxml_doc_validate(doc, nullptr, &report, nullptr, 0, nullptr)) return false;
    if (report.historical != 0 || report.introduced != 0) {
        std::fprintf(stderr, "Baseline validation not clean: historical=%llu current=%llu introduced=%llu\n",
                     static_cast<unsigned long long>(report.historical),
                     static_cast<unsigned long long>(report.current),
                     static_cast<unsigned long long>(report.introduced));
        return false;
    }
    return true;
}

// One child per scenario. The parent builds inputs and independently checks
// the resulting archive, keeping both activities outside the RSS high-water mark.
auto measure(openxml_env_t* env, const char* input, const char* output, std::string_view part_uri,
             std::string_view edit, StageTimings& timings) -> IterationStats {
    openxml_doc_t* doc{};
    {
        const auto t0 = Clock::now();
        const auto data = read_file(input);
        const auto t1 = Clock::now();
        if (data.empty()) return {.ok = false};
        timings.read_us = std::chrono::duration<double, std::micro>(t1 - t0).count();
        timings.input_bytes = data.size();
        if (openxml_doc_open_zip(env, data.data(), data.size(), nullptr, &doc)) return {.ok = false};
        const auto t2 = Clock::now();
        timings.open_us = std::chrono::duration<double, std::micro>(t2 - t1).count();
    }
    openxml::fluent::Document root(doc, openxml_doc_release);
    if (!edit.empty() && !edit_part(doc, part_uri, edit, timings.edit_us, timings.prepare_us)) {
        return {.ok = false};
    }

    openxml_blob_lease_t* raw{};
    const auto ts0 = Clock::now();
    if (openxml_doc_save_zip(doc, &raw, nullptr)) return {.ok = false};
    const auto ts1 = Clock::now();
    timings.save_zip_us = std::chrono::duration<double, std::micro>(ts1 - ts0).count();
    std::unique_ptr<openxml_blob_lease_t, decltype(&openxml_blob_release)> lease(raw, openxml_blob_release);
    root.reset();
    const void* bytes{};
    uint64_t size{};
    if (openxml_blob_data(raw, &bytes, &size) || !size) return {.ok = false};
    timings.output_bytes = size;
    const auto tw0 = Clock::now();
    std::ofstream file(output, std::ios::binary | std::ios::trunc);
    file.write(static_cast<const char*>(bytes), static_cast<std::streamsize>(size));
    file.close();
    const auto tw1 = Clock::now();
    timings.write_us = std::chrono::duration<double, std::micro>(tw1 - tw0).count();
    return {.bytes = size, .items = 1, .ok = file.good()};
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 5) {
        std::fprintf(stderr, "Usage: bench_save input.zip output.zip edit.xml|- size-label [--part uri] [options]\n");
        return 1;
    }
    if (std::ifstream(argv[2], std::ios::binary)) {
        std::fprintf(stderr, "Use a new output path for each benchmark process\n");
        return 1;
    }
    std::string_view part_uri = "xl/worksheets/sheet1.xml";
    std::vector<char*> filtered;
    filtered.push_back(argv[0]);
    for (int i = 5; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--part" && i + 1 < argc) {
            part_uri = argv[++i];
        } else {
            filtered.push_back(argv[i]);
        }
    }
    const auto cfg = parse_config(static_cast<int>(filtered.size()), filtered.data());
    const bool dirty = std::string_view(argv[3]) != "-";
    const std::string edit = dirty ? read_file(argv[3]) : std::string{};
    if (dirty && edit.empty()) return 1;
    auto env = openxml::fluent::environment();
    if (!env) return 1;
    const std::string_view size_label = argv[4];
    if (size_label == "sheets_1000" || size_label == "nested_rewind" || size_label == "nested_commit") {
        if (edit.empty() || edit.find("</sheetData>") == edit.npos) return 1;
        return stress_package(env->get(), argv[1], argv[2], edit, size_label, cfg);
    }
    const bool is_complex =
        size_label == "complex_xlsx_25mb" ||
        size_label == "complex_docx_25mb" ||
        size_label == "complex_xlsx_50mb";
    if (!is_complex && size_label != "50mb" && size_label != "100mb") return 1;
    if (is_complex && !check_baseline_clean(env->get(), argv[1])) return 1;

    const std::string scenario = std::string(dirty ? "edit_" : "clean_") + argv[4];
    std::vector<Result> results;
    std::vector<double> save_samples, total_samples;
    std::vector<double> open_samples, edit_samples, prepare_samples, io_samples;
    IterationStats stats{};
    StageTimings last_timings{};
    for (int i = -cfg.warmup; i < cfg.reps; ++i) {
        StageTimings timings{};
        const auto start = Clock::now();
        stats = measure(env->get(), argv[1], argv[2], part_uri, edit, timings);
        const auto elapsed = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
        if (!stats.ok) {
            std::fprintf(stderr, "Save failed: %s iteration %d\n", scenario.c_str(), i);
            return 1;
        }
        if (i >= 0) {
            save_samples.push_back(timings.save_zip_us);
            total_samples.push_back(elapsed);
            open_samples.push_back(timings.open_us);
            edit_samples.push_back(timings.edit_us);
            prepare_samples.push_back(timings.prepare_us);
            io_samples.push_back(timings.read_us + timings.write_us);
            last_timings = timings;
        }
    }
    if (is_complex) {
        const std::string label(size_label);
        const IterationStats in_stats{.bytes = last_timings.input_bytes, .items = 1, .ok = true};
        const IterationStats edit_stats{.bytes = edit.size(), .items = 1, .ok = true};
        const IterationStats io_stats{.bytes = last_timings.input_bytes + last_timings.output_bytes, .items = 1, .ok = true};
        record_samples(cfg, "complex", "complex_e2e_" + label, total_samples, stats, 0, results);
        record_samples(cfg, "complex", "complex_open_" + label, open_samples, in_stats, 0, results);
        record_samples(cfg, "complex", "complex_edit_" + label, edit_samples, edit_stats, 0, results);
        record_samples(cfg, "complex", "complex_prepare_" + label, prepare_samples, edit_stats, 0, results);
        record_samples(cfg, "complex", "complex_save_zip_" + label, save_samples, stats, 0, results);
        record_samples(cfg, "complex", "complex_io_" + label, io_samples, io_stats, 0, results);
    } else {
        record_samples(cfg, "save", "save_e2e_" + scenario, total_samples, stats, 0, results);
        record_samples(cfg, "save", "save_zip_" + scenario, save_samples, stats, 0, results);
    }
    if (!results.front().mem.peak_working_set_bytes) return 1;
    return write_json(cfg.json_path, results) ? 0 : 1;
}
