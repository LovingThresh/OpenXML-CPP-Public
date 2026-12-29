#pragma once

/**
 * @file PackageTypes.hpp
 * @brief Shared environment, change sets, package operations and drawing values.
 */

#include "ox/Memory.hpp"
#include <span>
#include <string_view>

namespace ox {

using Text = std::string_view;
class ImmutableRenderSnapshot;
struct ViewPins {
    uint64_t count{}, oldest_id{}, oldest_revision{}, lag{};
};
struct EnvControlBlock {
    std::mutex views_gate;
    ImmutableRenderSnapshot* views{};
    auto view_pins(uint64_t root, uint64_t revision) noexcept -> ViewPins;
    EnvAllocator memory;
    alignas(64) std::atomic_size_t leases{};
    struct alignas(64) ResultLeases { std::atomic_size_t count{}; };
    ResultLeases results[reader_lanes]{};

    // A result is a leaf. Its creator holds a non-result lease until after
    // publication. Once environment admission is closed and leases is zero,
    // result counts can only decrease, even on cross-thread releases.
    bool busy() const noexcept {
        if (leases.load(std::memory_order_acquire)) return true;
        for (const auto& lane : results)
            if (lane.count.load(std::memory_order_acquire)) return true;
        return false;
    }
    BlobStore blobs{memory};
    std::atomic_bool recording{};
    explicit EnvControlBlock(const Limits& limits) noexcept : memory(limits) {}
    static auto initialize() noexcept -> bool;
    auto validate(std::span<const std::byte> bytes) noexcept -> Expected<void>;
};
using Environment = EnvControlBlock;

struct Receipt {
    std::uint64_t processed = 0;
    std::uint64_t failed = UINT64_MAX;
};
struct Style {
    Text name = "Normal", font = "Calibri";
    std::int32_t size_pt100 = 1100;
    std::uint32_t rgba = 0x000000ff;
    bool bold{}, italic{};
};

enum class ChangeKind : uint32_t {
    Unknown, Appearance, Styles, Theme, Master, Numbering, Relationships, Media, Structure, Content
};
struct PartChange {
    Text uri;
    uint64_t generation;
    ChangeKind kind;
};
enum class ChangeScope : uint32_t { None, Parts, Document };
struct ChangeSet {
    ChangeScope scope;
    std::span<const PartChange> parts;
};
struct CoreProperties {
    Blob title, subject, creator, keywords, description, category, revision;
    Blob last_modified_by, created, modified;
};
struct CorePropertiesPatch {
    uint32_t mask{};
    Text title, subject, creator, keywords, description, category, revision;
};
struct CleanupSummary {
    uint64_t removed_items{};
    uint64_t modified_parts{};
};
struct PlaceholderMatch {
    Blob key, full_match, location;
};
struct PartInfo {
    Text uri, content_type;
    uint64_t size_bytes{}, generation{};
    bool compressed{};
};
struct PartXmlContent {
    Blob uri, content_type, xml;
    Sha256Hex sha256{};
    uint64_t total_bytes{};
    bool truncated{};
};
struct WritePartXmlOptions {
    Text expected_sha256;
    bool has_expected_sha256{};
    bool allow_opc_metadata{};
    bool validate{};
};
namespace opc { struct ZipPlan; }
struct PreparedCopy {
    struct Release {
        void operator()(opc::ZipPlan*) const noexcept;
    };
    std::unique_ptr<opc::ZipPlan, Release> plan;
    Blob bytes;
};
struct CopyPackageResult {
    Sha256Hex sha256{};
    uint64_t byte_length{};
    uint32_t part_count{};
    Blob base64;
    bool written{};
};
struct DrawingChartSeriesSpec {
    Text name{};
    std::span<const double> values{};
    Text color{};
};

struct DrawingChartAxisSpec {
    bool present{};
    Text title{};
    Text number_format{};
    bool has_min{};
    double min_val{};
    bool has_max{};
    double max_val{};
};

struct DrawingChartDataLabelsSpec {
    bool present{};
    bool show_value{};
    bool show_category_name{};
    bool show_series_name{};
    bool show_percent{};
};

struct AddImageOptions {
    Bytes data{};
    Text path{};
    Text mime_type{};
    Text name{};
    bool has_data{};
    bool has_path{};
    bool has_mime_type{};
    bool has_name{};
};
struct AddImageResult {
    Blob uri;
    Blob mime_type;
    Blob captured_bytes;
    Sha256Hex sha256{};
    uint64_t size_bytes{};
    bool deduplicated{};
};

struct PackageRoot;

auto sha256(Bytes) noexcept -> Sha256Hex;
auto publish_file(Text path, Text expected, Bytes content, const Sha256Hex& digest) noexcept -> FileOutcome;
auto write_file(Text path, bool overwrite, Bytes content, const Sha256Hex& digest) noexcept -> FileOutcome;

} // namespace ox
