/// 16 - Throwing Layer & LiveSession: optional exceptions, .expected() interop, HostFence, and exec().
/// Shows how desktop apps can opt into openxml::fluent::throwing while sharing primary helpers.
#include <openxml/fluent.hpp>
#include "SampleFiles.hpp"

#include <cstdio>

namespace {

// Reusable helpers always accept primary openxml::fluent types even when the app uses throwing.
auto prepare_host_document(openxml::fluent::Document& doc) -> openxml::fluent::Status {
    return doc.word().batch()
        .add_heading(1, "Host Document")
        .add_paragraph("Initial host document")
        .finish();
}

} // namespace

using namespace openxml::fluent::throwing;

int main() try {
    sample::Files files;
    sample::require(static_cast<bool>(files), "Cannot create a private sample directory");
    auto env = Env::create();
    sample::require(Env::operation_count() > 0, "Empty operation catalog");
    auto doc = env.create_word();

    // Bridge from throwing::Document into a primary-layer helper via .expected().
    openxml::fluent::unwrap(prepare_host_document(doc.expected()));

    // Transfer ownership into a fenced LiveSession so host checks guard every edit.
    auto live = LiveSession::take(doc);
    HostFence fence(live.canonical_sha256());
    fence.host_token("host-session-1");
    live.check_fence(fence);

    auto word = live.word(fence);
    word.add_paragraph("Host-fenced fluent edit");

    // Low-level escape hatch: invoke any typed C ABI request directly with compile-time bit checks.
    auto request = init_request<openxml_cmd_word_add_paragraph_t>();
    request.text = to_str("Host-fenced ABI edit");
    set_present<2>(request.present_bits);
    live.exec(fence, request);

    // Shrink permissions to read-only and verify writes fail with OPENXML_ERR_READ_ONLY.
    live.restrict_perms(OPENXML_SESSION_PERM_READ);
    const auto revision = live.info().doc_revision;
    try {
        word.add_paragraph("Denied edit");
        sample::require(false, "Read-only session accepted a write");
    } catch (const Exception& error) {
        if (error.error().code != OPENXML_ERR_READ_ONLY) throw;
    }
    sample::require(live.info().doc_revision == revision, "Rejected edit changed the revision");
    live.detach();
    std::puts("16_throwing_and_live_session: ok");
} catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
