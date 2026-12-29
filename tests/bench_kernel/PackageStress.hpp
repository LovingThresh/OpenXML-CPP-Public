#pragma once
#include "BenchHarness.hpp"
#include <openxml/fluent/Environment.hpp>
#include <fstream>
#include <memory>

namespace ox::bench {
inline auto stress_package(openxml_env_t* env, const char* input, const char* output,
                           std::string_view edit, std::string_view label, const Config& cfg) -> int {
    using Clock = std::chrono::steady_clock;
    const bool path = label == "sheets_1000";
    const bool rewind = label == "nested_rewind";
    const auto uri = std::string_view("xl/worksheets/sheet991.xml");
    openxml_str_t name{uri.data(), static_cast<uint32_t>(uri.size()), 0};
    std::vector<std::string> changes;
    if (path) {
        changes.emplace_back(edit);
    } else {
        auto xml = std::string(edit);
        for (int i = 2; i <= 51; ++i) {
            xml.insert(xml.find("</sheetData>"), "<row r=\"" + std::to_string(i) + "\"/>");
            changes.push_back(xml);
        }
    }
    std::vector<double> elapsed, saves;
    uint64_t size = 0;
    for (int rep = -cfg.warmup; rep < cfg.reps; ++rep) {
        const std::string target = std::string(output) + "." + std::to_string(rep);
        const auto start = Clock::now();
        // The caller retains the input buffer through publication. Measure
        // file output separately from the existing Blob-lease benchmark.
        std::ifstream in(input, std::ios::binary | std::ios::ate);
        const auto bytes = static_cast<std::streamsize>(in.tellg());
        if (bytes <= 0 || bytes > (256 << 20)) return 1;
        std::string data(static_cast<size_t>(bytes), '\0');
        in.seekg(0);
        if (!in.read(data.data(), bytes)) return 1;
        openxml_doc_t* doc{};
        if (openxml_doc_open_zip(env, data.data(), data.size(), nullptr, &doc)) return 1;
        openxml::fluent::Document root(doc, openxml_doc_release);
        const auto begin = Clock::now();
        openxml_tx_t* tx{};
        if (openxml_tx_begin(doc, nullptr, &tx)) return 1;
        std::unique_ptr<openxml_tx_t, decltype(&openxml_tx_release)> guard(tx, openxml_tx_release);
        uint64_t marks[20]{};
        if (!path) {
            for (auto& mark : marks)
                if (openxml_tx_savepoint(tx, &mark)) return 1;
        }
        for (const auto& xml : changes) {
            openxml_str_t value{xml.data(), static_cast<uint32_t>(xml.size()), 0};
            if (openxml_tx_write_xml(tx, &name, &value, nullptr)) return 1;
        }
        if (rewind && openxml_tx_rollback_to(tx, marks[0])) return 1;
        uint64_t candidate{};
        if (openxml_tx_prepare(tx, &candidate, nullptr) || openxml_tx_publish(tx, candidate)) return 1;
        guard.reset();
        const auto prepared = Clock::now();
        if (path) {
            openxml_view_t* raw{};
            if (openxml_view_acquire(doc, &raw)) return 1;
            openxml::fluent::View view(raw, openxml_view_release);
            openxml_cmd_package_copy_package_t req{};
            req.hdr.struct_size = sizeof(req);
            req.present_bits[0] = 1;
            req.path = {target.data(), static_cast<uint32_t>(target.size()), 0};
            openxml_result_t* result{};
            if (openxml_package_metadata_copy_package(raw, &req, &result, nullptr)) return 1;
            openxml_result_release(result);
        }
        const auto end = Clock::now();
        uint32_t state{};
        uint64_t revision{};
        if (openxml_doc_state(doc, &state, &revision) || revision != (rewind ? 0u : 1u)) return 1;
        if (!path) {
            openxml_blob_lease_t* blob{};
            if (openxml_doc_part(doc, &name, &blob, nullptr)) return 1;
            const void* addr{};
            uint64_t n{};
            bool valid = !openxml_blob_data(blob, &addr, &n);
            if (valid) {
                std::string_view actual(static_cast<const char*>(addr), static_cast<size_t>(n));
                valid = rewind ? actual.find("<v>991</v>") != actual.npos : actual == changes.back();
            }
            openxml_blob_release(blob);
            if (!valid) return 1;
        }
        if (rep >= 0) {
            elapsed.push_back(std::chrono::duration<double, std::micro>(end - (path ? start : begin)).count());
            if (path) saves.push_back(std::chrono::duration<double, std::micro>(end - prepared).count());
        }
        size = data.size();
    }
    std::vector<Result> results;
    IterationStats stats{.bytes = path ? size : 0, .items = changes.size()};
    record_samples(cfg, "package", label, elapsed, stats, 0, results);
    if (path) record_samples(cfg, "package", "sheets_path_save", saves, stats, 0, results);
    return write_json(cfg.json_path, results) ? 0 : 1;
}
} // namespace ox::bench
