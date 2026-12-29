/// 06 - Differential Validation: why OpenXML-CPP compares before/after ECMA-376 findings.
/// Real-world Office files often carry pre-existing warnings; `no_regressions()` checks that
/// your edits introduced zero new schema issues, while `validate_package()` checks raw ZIP bytes.
#include <openxml/fluent.hpp>

#include <array>
#include <cstdint>
#include <cstdio>
#include <expected>

using namespace openxml::fluent;

namespace {

auto run() -> Status {
    auto env = Env::create();
    if (!env) return std::unexpected(env.error());
    auto doc = env->create_word();
    if (!doc) return std::unexpected(doc.error());

    auto written = doc->transact([](Transaction& tx) -> Status {
        return tx.word().batch()
            .add_heading(1, "Validation Check")
            .add_paragraph("Verified against ECMA-376 rules.")
            .finish();
    });
    if (!written) return written;

    // Differential validation tracks historical vs. current vs. newly introduced issues.
    auto report = doc->validate();
    if (!report) return std::unexpected(report.error());
    if (!report->no_regressions() || report->summary.introduced != 0) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    // Export in memory and verify the serialized ZIP package itself passes structural checks.
    auto bytes = doc->save_zip();
    if (!bytes) return std::unexpected(bytes.error());
    if (auto valid_zip = env->validate_package(bytes->bytes()); !valid_zip) {
        return valid_zip;
    }

    // Corrupted archive bytes are rejected cleanly without throwing or crashing.
    const std::array<uint8_t, 8> garbage{'N', 'O', 'T', '_', 'A', 'Z', 'I', 'P'};
    auto bad = env->validate_package(garbage);
    if (bad) return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));

    std::printf("06_differential_validation: ok (historical=%llu current=%llu introduced=%llu clean=%s)\n",
                static_cast<unsigned long long>(report->summary.historical),
                static_cast<unsigned long long>(report->summary.current),
                static_cast<unsigned long long>(report->summary.introduced),
                report->clean() ? "true" : "false");
    return {};
}

} // namespace

int main() {
    if (auto status = run(); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    return 0;
}
