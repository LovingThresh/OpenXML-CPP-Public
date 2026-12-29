#include <openxml/c/openxml_session.h>
#include <openxml/fluent/Environment.hpp>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#endif

#include <array>
#include <atomic>
#if !defined(__wasm__)
#include <barrier>
#ifdef OPENXML_HANDLE_PROBES
#include "HandleProbe.hpp"
#endif
#endif
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "LiveSession:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace {

openxml_str_t str(std::string_view sv) {
    openxml_str_t out{};
    out.ptr = sv.data();
    out.byte_len = static_cast<uint32_t>(sv.size());
    return out;
}

std::string_view as_sv(openxml_str_t s) {
    return s.ptr && s.byte_len ? std::string_view(s.ptr, s.byte_len) : std::string_view{};
}

std::string read_lease(openxml_blob_lease_t* lease) {
    const void* data = nullptr;
    uint64_t size = 0;
    if (openxml_blob_data(lease, &data, &size) != OPENXML_OK || !data || !size) return {};
    return std::string(static_cast<const char*>(data), static_cast<std::size_t>(size));
}

bool value_find_text(const openxml_result_view_t* view, std::string_view key, std::string& out) {
    if (!view || !view->nodes.ptr || !view->nodes.len) return false;
    const auto* base = static_cast<const std::byte*>(view->nodes.ptr);
    const std::string_view pool = as_sv(view->utf8_pool);
    for (uint32_t i = 0; i < view->nodes.len; ++i) {
        const auto& n = *reinterpret_cast<const openxml_value_node_t*>(base + std::size_t(i) * view->nodes.elem_stride);
        if (n.parent_idx != 0u) continue;
        const std::string_view k = pool.substr(n.key_offset, n.key_len);
        if (k == key && n.kind == OPENXML_VALUE_KIND_TEXT) {
            out.assign(pool.substr(n.text_offset, n.text_len));
            return true;
        }
    }
    return false;
}

bool value_find_int(const openxml_result_view_t* view, std::string_view key, int64_t& out,
                    uint32_t kind = OPENXML_VALUE_KIND_INTEGER) {
    if (!view || !view->nodes.ptr || !view->nodes.len) return false;
    const auto* base = static_cast<const std::byte*>(view->nodes.ptr);
    const std::string_view pool = as_sv(view->utf8_pool);
    for (uint32_t i = 0; i < view->nodes.len; ++i) {
        const auto& n = *reinterpret_cast<const openxml_value_node_t*>(base + std::size_t(i) * view->nodes.elem_stride);
        if (n.parent_idx != 0u) continue;
        const std::string_view k = pool.substr(n.key_offset, n.key_len);
        if (k == key && n.kind == kind) {
            out = n.integer_value;
            return true;
        }
    }
    return false;
}

bool check_zero_budgets(openxml_env_t* env) {
    for (uint32_t i = 0; i < 7u; ++i) {
        uint64_t used = 1, limit = 0;
        if (openxml_env_budget(env, i, &used, &limit) != OPENXML_OK || used != 0) return false;
    }
    return true;
}

std::string make_flat_docx(std::string_view body_text, std::string_view color_hex = "112233") {
    std::string xml;
    xml += "<pkg:package xmlns:pkg=\"http://schemas.microsoft.com/office/2006/xmlPackage\">";
    xml += "<pkg:part pkg:name=\"/_rels/.rels\" pkg:contentType=\"application/vnd.openxmlformats-package.relationships+xml\"><pkg:xmlData>";
    xml += "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    xml += "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>";
    xml += "</Relationships></pkg:xmlData></pkg:part>";
    xml += "<pkg:part pkg:name=\"/word/document.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"><pkg:xmlData>";
    xml += "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body>";
    xml += "<w:p><w:r><w:rPr><w:color w:val=\"";
    xml += color_hex;
    xml += "\"/></w:rPr><w:t>";
    xml += body_text;
    xml += "</w:t></w:r></w:p></w:body></w:document></pkg:xmlData></pkg:part></pkg:package>";
    return xml;
}

std::string make_zip_docx_bytes(openxml_env_t* env, std::string_view text, std::string_view color_hex = "112233") {
    const std::string flat = make_flat_docx(text, color_hex);
    openxml_doc_t* doc = nullptr;
    if (openxml_doc_open_flat(env, flat.data(), flat.size(), OPENXML_SESSION_PACKAGE, nullptr, &doc) != OPENXML_OK) {
        return {};
    }
    openxml_blob_lease_t* lease = nullptr;
    std::string zip;
    if (openxml_doc_save_zip(doc, &lease, nullptr) == OPENXML_OK && lease) {
        zip = read_lease(lease);
        openxml_blob_release(lease);
    }
    openxml_doc_release(doc);
    return zip;
}

std::string get_sha256(openxml_session_t* session) {
    char buf[65]{};
    if (openxml_session_canonical_sha256(session, buf, sizeof(buf)) != OPENXML_OK) return {};
    return std::string(buf, 64);
}

#if !defined(__wasm__)
#ifdef OPENXML_HANDLE_PROBES
int test_release_during_query() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    const auto flat = make_flat_docx("Pinned");
    openxml_doc_t* doc{};
    openxml_view_t* view{};
    REQUIRE(!openxml_doc_open_flat(env->get(), flat.data(), flat.size(), OPENXML_SESSION_PACKAGE, nullptr, &doc));
    REQUIRE(!openxml_view_acquire(doc, &view));
    openxml_doc_release(doc);
    std::barrier<> rendezvous(2);
    openxml_cmd_package_list_parts_t req{};
    req.hdr.struct_size = sizeof(req);
    const auto op = OPENXML_OP_PACKAGE_INSPECT_LIST_PARTS;
    openxml_result_t* result{};
    int rc = -1;
    std::thread reader([&] {
        ox::abi::probe::context = &rendezvous;
        ox::abi::probe::after_query_pin = [](void* p) noexcept {
            ox::abi::probe::after_query_pin = nullptr;
            auto& b = *static_cast<std::barrier<>*>(p);
            b.arrive_and_wait();
            b.arrive_and_wait();
        };
        rc = openxml_view_exec(view, op, &req, &result, nullptr);
        if (ox::abi::probe::after_query_pin) rendezvous.arrive_and_drop();
    });
    rendezvous.arrive_and_wait();
    openxml_view_release(view);
    openxml_result_t* rejected{};
    const int stale = openxml_view_exec(view, op, &req, &rejected, nullptr);
    const int busy = openxml_env_destroy(env->get());
    rendezvous.arrive_and_wait();
    reader.join();
    REQUIRE(!rc && result && openxml_result_as_value(result) && !rejected);
    REQUIRE(stale == OPENXML_ERR_STALE_LOCATOR && busy == OPENXML_ERR_ENV_BUSY);
    openxml_result_release(result);
    REQUIRE(check_zero_budgets(env->get()));
    return 0;
}
#endif

enum class WhileApplying { Complete, Detach, ReleaseSession, ReleaseDoc };

int test_inflight_publish(WhileApplying action) {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    const auto flat = make_flat_docx("First");
    openxml_doc_t* doc{};
    REQUIRE(!openxml_doc_open_flat(env->get(), flat.data(), flat.size(), OPENXML_SESSION_PACKAGE, nullptr, &doc));
    struct Host {
        std::barrier<> rendezvous{2};
        std::atomic<unsigned> calls{}, applied{};
        bool read_ok{};
    } host;
    openxml_session_options_t opts;
    openxml_session_options_init(&opts);
    openxml_session_options_set_host(&opts, OPENXML_LIVE_HOST_KIND_GENERIC, str("token-A"));
    openxml_session_options_set_event_callback(&opts,
        [](void* ctx, openxml_session_t*, uint32_t kind, uint64_t) {
            if (kind == OPENXML_LIVE_EVENT_KIND_PATCH_APPLIED) ++static_cast<Host*>(ctx)->applied;
        }, &host);
    openxml_session_t* session{};
    REQUIRE(!openxml_session_attach(doc, &opts, &session));
    const auto initial = get_sha256(session);
    openxml_host_fence_t fence;
    openxml_host_fence_init(&fence);
    openxml_host_fence_set_sha256(&fence, str(initial));
    openxml_host_fence_set_host_token(&fence, str("token-A"));

    openxml_cmd_package_set_core_properties_t edit{};
    edit.hdr.struct_size = sizeof(edit);
    edit.present_bits[0] = 1;
    edit.title = str("Committed");
    openxml_edit_receipt_t receipt{};
    const auto op = OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES;
    REQUIRE(!openxml_session_cmd_exec(session, &fence, op, &edit, &receipt, nullptr, nullptr));
    REQUIRE(receipt.revision == 1);
    const auto current = get_sha256(session);
    REQUIRE(current.size() == 64 && current != initial);
    auto newer = fence;
    openxml_host_fence_set_sha256(&newer, str(current));
    openxml_host_fence_set_host_token(&newer, str("token-B"));
    openxml_host_fence_set_expected_revision(&newer, 1);
    openxml_host_fence_set_host_perms(&newer, OPENXML_SESSION_PERM_READ);

    auto apply = [](void* ctx, openxml_session_t* key, uint32_t, const void*, uint64_t) -> int32_t {
        auto& h = *static_cast<Host*>(ctx);
        if (++h.calls != 1) return OPENXML_ERR_PUBLISH_IO;
        openxml_session_info_t info;
        openxml_session_info_init(&info);
        h.read_ok = !openxml_session_info(key, &info) && info.doc_revision == 1 && info.base_revision == 0;
        h.rendezvous.arrive_and_wait();
        h.rendezvous.arrive_and_wait();
        return OPENXML_OK;
    };
    openxml_blob_lease_t* payload{};
    openxml_result_t* intent{};
    int first{};
    std::thread worker([&] {
        first = openxml_session_publish_patch(session, &fence, apply, &host, nullptr,
                                              &payload, &intent, nullptr, nullptr);
        if (!host.calls.load()) host.rendezvous.arrive_and_drop();
    });
    host.rendezvous.arrive_and_wait();
    const bool entered = host.calls.load() == 1;
    const auto second = entered ? openxml_session_publish_patch(session, &fence, apply, &host, nullptr,
                                                                nullptr, nullptr, nullptr, nullptr) : -1;
    const auto sync = openxml_session_sync_fence(session, &newer);
    edit.title = str("Must not commit");
    const auto write = openxml_session_cmd_exec(session, nullptr, op, &edit, &receipt, nullptr, nullptr);
    const auto restrict_session = openxml_session_restrict_perms(session, OPENXML_SESSION_PERM_READ);
    const auto restrict_doc = openxml_doc_restrict_writes(doc);
    const auto check = openxml_session_check_fence(session, &fence);
    openxml_live_patch_info_t preview{};
    preview.hdr.struct_size = sizeof(preview);
    const auto preview_rc = openxml_session_publish_patch(session, &fence, nullptr, nullptr,
                                                          &preview, nullptr, nullptr, nullptr, nullptr);
    int detach = OPENXML_OK;
    if (action == WhileApplying::Detach) detach = openxml_session_detach(session);
    if (action == WhileApplying::ReleaseSession) openxml_session_release(session);
    if (action == WhileApplying::ReleaseDoc) openxml_doc_release(doc);
    openxml_session_t* next{};
    const bool draining = action == WhileApplying::Detach || action == WhileApplying::ReleaseSession;
    const int attach = draining ? openxml_session_attach(doc, nullptr, &next) : OPENXML_OK;
    host.rendezvous.arrive_and_wait();
    worker.join();

    REQUIRE(entered && host.read_ok && host.calls == 1);
    REQUIRE(second == OPENXML_ERR_TX_CONFLICT && sync == OPENXML_ERR_TX_CONFLICT);
    REQUIRE(write == OPENXML_ERR_TX_CONFLICT && restrict_session == OPENXML_ERR_TX_CONFLICT);
    REQUIRE(restrict_doc == OPENXML_ERR_TX_CONFLICT && check == OPENXML_OK);
    REQUIRE(preview_rc == OPENXML_OK && preview.base_revision == 0 && preview.target_revision == 1);
    REQUIRE(detach == OPENXML_OK);
    openxml_session_info_t info;
    openxml_session_info_init(&info);
    if (action == WhileApplying::Complete) {
        REQUIRE(first == OPENXML_OK && host.applied == 1 && payload && intent);
        openxml_blob_release(payload);
        openxml_result_release(intent);
        REQUIRE(!openxml_session_info(session, &info) && info.base_revision == 1 && info.doc_revision == 1);
        REQUIRE(info.effective_perms == OPENXML_SESSION_PERM_ALL);
        REQUIRE(openxml_session_check_fence(session, &fence) == OPENXML_ERR_HOST_FENCE_CONFLICT);
        openxml_host_fence_set_sha256(&fence, str(current));
        REQUIRE(!openxml_session_check_fence(session, &fence));
        REQUIRE(!openxml_session_sync_fence(session, &newer));
        REQUIRE(!openxml_session_check_fence(session, &newer));
        REQUIRE(openxml_session_check_fence(session, &fence) == OPENXML_ERR_HOST_FENCE_CONFLICT);
        REQUIRE(!openxml_session_info(session, &info) && info.effective_perms == OPENXML_SESSION_PERM_READ);
    } else {
        REQUIRE(first == OPENXML_ERR_DOC_DETACHED && !host.applied && !payload && !intent);
        if (action == WhileApplying::ReleaseSession) {
            REQUIRE(openxml_session_info(session, &info) == OPENXML_ERR_STALE_LOCATOR);
        } else {
            REQUIRE(!openxml_session_info(session, &info) && info.detached && !info.base_revision);
        }
        if (draining) {
            REQUIRE(attach == OPENXML_ERR_TX_CONFLICT && !next);
            REQUIRE(!openxml_session_attach(doc, nullptr, &next));
            openxml_session_release(next);
        }
    }
    if (action != WhileApplying::ReleaseSession) openxml_session_release(session);
    if (action != WhileApplying::ReleaseDoc) openxml_doc_release(doc);
    REQUIRE(check_zero_budgets(env->get()));
    return 0;
}

int test_take_attach_races() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    const std::string flat = make_flat_docx("Race Test");
    for (int round = 0; round < 50; ++round) {
        openxml_doc_t* doc = nullptr;
        REQUIRE(openxml_doc_open_flat(env->get(), flat.data(), flat.size(),
                                      OPENXML_SESSION_FRAGMENT, nullptr, &doc) == OPENXML_OK);
        std::atomic<int> ready{0};
        std::atomic<bool> go{false};
        std::atomic<int> winners{0};
        std::atomic<int> bad_errors{0};
        std::array<openxml_session_t*, 8> sessions{};
        std::array<std::thread, 8> threads;
        const bool mix_attach = (round % 2) == 1;
        for (size_t i = 0; i < threads.size(); ++i) {
            threads[i] = std::thread([&, i] {
                openxml_session_options_t opts;
                openxml_session_options_init(&opts);
                ready.fetch_add(1, std::memory_order_release);
                while (!go.load(std::memory_order_acquire)) {}
                openxml_session_t* s = nullptr;
                int32_t rc = (mix_attach && (i % 2 == 1))
                                 ? openxml_session_attach(doc, &opts, &s)
                                 : openxml_session_take(doc, &opts, &s);
                if (rc == OPENXML_OK && s) {
                    winners.fetch_add(1, std::memory_order_relaxed);
                    sessions[i] = s;
                } else if (rc != OPENXML_ERR_TX_CONFLICT && rc != OPENXML_ERR_DOC_DETACHED &&
                           rc != OPENXML_ERR_STALE_LOCATOR) {
                    bad_errors.fetch_add(1, std::memory_order_relaxed);
                }
            });
        }
        while (ready.load(std::memory_order_acquire) != static_cast<int>(threads.size())) {}
        go.store(true, std::memory_order_release);
        for (auto& t : threads) t.join();
        REQUIRE(winners.load() == 1);
        REQUIRE(bad_errors.load() == 0);
        for (auto* s : sessions) {
            if (s) openxml_session_release(s);
        }
        openxml_doc_release(doc);
    }
    REQUIRE(check_zero_budgets(env->get()));
    return 0;
}

int test_weak_attach_anti_uaf() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    const std::string flat = make_flat_docx("Weak Attach");
    for (int round = 0; round < 30; ++round) {
        openxml_doc_t* doc = nullptr;
        REQUIRE(openxml_doc_open_flat(env->get(), flat.data(), flat.size(),
                                      OPENXML_SESSION_FRAGMENT, nullptr, &doc) == OPENXML_OK);
        openxml_session_options_t opts;
        openxml_session_options_init(&opts);
        openxml_session_t* session = nullptr;
        REQUIRE(openxml_session_attach(doc, &opts, &session) == OPENXML_OK);

        std::atomic<bool> start{false};
        std::atomic<int> unexpected{0};
        std::atomic<int> saw_detached{0};
        std::array<std::thread, 4> readers;
        for (auto& t : readers) {
            t = std::thread([&] {
                while (!start.load(std::memory_order_acquire)) {}
                for (int k = 0; k < 200; ++k) {
                    openxml_view_t* v = nullptr;
                    int32_t rc = openxml_session_view_acquire(session, &v);
                    if (rc == OPENXML_OK && v) {
                        openxml_view_release(v);
                    } else if (rc == OPENXML_ERR_DOC_DETACHED) {
                        saw_detached.fetch_add(1, std::memory_order_relaxed);
                    } else {
                        unexpected.fetch_add(1, std::memory_order_relaxed);
                    }
                }
            });
        }
        start.store(true, std::memory_order_release);
        openxml_doc_release(doc);
        for (auto& t : readers) t.join();
        REQUIRE(unexpected.load() == 0);

        openxml_session_info_t info;
        openxml_session_info_init(&info);
        REQUIRE(openxml_session_info(session, &info) == OPENXML_OK);
        REQUIRE(info.detached == 1u);
        REQUIRE(info.effective_perms == 0u);
        openxml_view_t* v = nullptr;
        REQUIRE(openxml_session_view_acquire(session, &v) == OPENXML_ERR_DOC_DETACHED);
        openxml_session_release(session);
    }
    REQUIRE(check_zero_budgets(env->get()));
    return 0;
}
#endif

int test_history_window(bool large) {
    std::string flat = make_flat_docx("Window");
    if (large) {
        std::string extra;
        for (int i = 0; i < 66; ++i) {
            extra += R"(<pkg:part pkg:name="/extra/p)" + std::to_string(i) +
                     R"(.xml" pkg:contentType="application/xml"><pkg:xmlData><p/></pkg:xmlData></pkg:part>)";
        }
        flat.insert(flat.find("</pkg:package>"), extra);
    }
    openxml_env_options_t limits{};
    limits.hdr.struct_size = sizeof(limits);
    limits.present_bits[0] = UINT64_C(1) << OPENXML_BUDGET_SHARED_BASELINE;
    limits.shared_baseline = 256u << 10;
    openxml_env_t* env{};
    openxml_doc_t* doc{};
    REQUIRE(!openxml_env_create(&limits, &env));
    REQUIRE(!openxml_doc_open_flat(env, flat.data(), flat.size(), OPENXML_SESSION_PACKAGE, nullptr, &doc));
    openxml_session_t* session{};
    openxml_cmd_package_write_part_xml_t req{};
    req.hdr.struct_size = sizeof(req);
    req.part_uri = str("word/document.xml");
    openxml_edit_receipt_t receipt{};
    auto write = [&](const char* label) {
        const std::string xml = std::string(R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>)") +
            label + "</w:t></w:r></w:p></w:body></w:document>";
        req.xml = str(xml);
        const auto op = OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML;
        return session ? openxml_session_cmd_exec(session, nullptr, op, &req, &receipt, nullptr, nullptr)
                       : openxml_cmd_exec(doc, nullptr, op, &req, &receipt, nullptr);
    };
    const std::string wrong(64, '0');
    auto history = [&](uint64_t base, const std::string& hash, int expected, bool verified,
                       openxml_view_t* pinned = nullptr, std::string* target = nullptr) {
        openxml_view_t* view = pinned;
        if (!view && openxml_view_acquire(doc, &view)) return false;
        openxml_cmd_package_patch_intent_t intent{};
        intent.hdr.struct_size = sizeof(intent);
        intent.host_token = str("history");
        intent.expected_revision = base;
        intent.present_bits[0] = 1;
        intent.selection_hash = str(hash);
        openxml_result_t* result{};
        const int code = openxml_package_live_patch_intent(view, &intent, &result, nullptr);
        int64_t flag = -1;
        const bool ok = code == expected && (code ? !result :
            value_find_int(openxml_result_as_value(result), "fence_verified", flag, OPENXML_VALUE_KIND_BOOL)
                && flag == int(verified) &&
                (!target || value_find_text(openxml_result_as_value(result), "target_canonical_sha256", *target)));
        if (result) openxml_result_release(result);
        if (!pinned) openxml_view_release(view);
        return ok;
    };
    // Force session node allocation to fail after the claim. Drop all ballast
    // before editing, so the next command tests rollback of the claim itself.
    std::vector<openxml_cancel_t*> ballast;
    openxml_cancel_t* cancel{};
    while (!openxml_cancel_create(env, &cancel)) ballast.push_back(cancel);
    REQUIRE(!ballast.empty());
    REQUIRE(openxml_session_attach(doc, nullptr, &session) == OPENXML_ERR_BUDGET_EXCEEDED && !session);
    for (auto* handle : ballast) openxml_cancel_release(handle);
    REQUIRE(!write("after-failure"));
    const int drift = large ? OPENXML_OK : OPENXML_ERR_HOST_FENCE_CONFLICT;
    REQUIRE(history(0, wrong, drift, false));
    REQUIRE(!openxml_session_attach(doc, nullptr, &session));
    const auto first = get_sha256(session);
    REQUIRE(!write("tracked"));
    openxml_view_t* second_view{};
    REQUIRE(!openxml_view_acquire(doc, &second_view));
    // Keep the old view cold until the next exchange, then use its independent
    // digest to check reconstruction of the prior version on the new root.
    REQUIRE(!write("tracked-again"));
    std::string second;
    REQUIRE(history(1, wrong, OPENXML_ERR_HOST_FENCE_CONFLICT, false, second_view));
    REQUIRE(history(1, first, OPENXML_OK, true, second_view, &second));
    openxml_view_release(second_view);
    REQUIRE(first != second && history(2, wrong, OPENXML_ERR_HOST_FENCE_CONFLICT, false));
    REQUIRE(history(2, second, OPENXML_OK, true));
    REQUIRE(!openxml_session_detach(session));
    openxml_session_release(session);
    session = nullptr;
    REQUIRE(!write("after-detach") && history(3, wrong, drift, false));
    REQUIRE(!openxml_session_attach(doc, nullptr, &session));
    openxml_session_release(session);
    session = nullptr;
    REQUIRE(!write("after-release") && history(4, wrong, drift, false));
    openxml_blob_lease_t* saved{};
    REQUIRE(!openxml_doc_save_zip(doc, &saved, nullptr));
    const auto zip = read_lease(saved);
    openxml_blob_release(saved);
    openxml_doc_release(doc);
    REQUIRE(!openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc));
    openxml_view_t* reopened{};
    REQUIRE(!openxml_view_acquire(doc, &reopened));
    openxml_blob_lease_t* part{};
    REQUIRE(!openxml_view_part(reopened, &req.part_uri, &part, nullptr));
    REQUIRE(read_lease(part).find("<w:t>after-release</w:t>") != std::string::npos);
    openxml_blob_release(part);
    openxml_view_release(reopened);
    openxml_doc_release(doc);
    REQUIRE(check_zero_budgets(env) && !openxml_env_destroy(env));
    return 0;
}

int test_commit_outcomes() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    openxml_doc_t* doc{};
    REQUIRE(!openxml_doc_create(env->get(), &doc));
    struct Events { unsigned count{}; uint64_t revision{}; bool reentered{}; } events;
    openxml_session_options_t opts;
    openxml_session_options_init(&opts);
    openxml_session_options_set_event_callback(&opts,
        [](void* ctx, openxml_session_t* key, uint32_t kind, uint64_t revision) {
            if (kind != OPENXML_LIVE_EVENT_KIND_COMMITTED) return;
            auto& log = *static_cast<Events*>(ctx);
            ++log.count;
            log.revision = revision;
            openxml_session_info_t info;
            openxml_session_info_init(&info);
            log.reentered = !openxml_session_info(key, &info) && info.doc_revision == revision;
        }, &events);
    openxml_session_t* session{};
    REQUIRE(!openxml_session_attach(doc, &opts, &session));
    openxml_cmd_package_remove_comments_t clean{};
    clean.hdr.struct_size = sizeof(clean);
    openxml_edit_receipt_t no_change{};
    REQUIRE(!openxml_session_cmd_exec(session, nullptr, OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS,
                                      &clean, &no_change, nullptr, nullptr));
    REQUIRE(!events.count && !no_change.revision);
    openxml_cancel_t* cancelled{};
    REQUIRE(!openxml_cancel_create(env->get(), &cancelled) && !openxml_cancel_request(cancelled));
    REQUIRE(openxml_session_cmd_exec(session, nullptr, OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS,
                                     &clean, &no_change, nullptr, cancelled) == OPENXML_ERR_CANCELLED);
    openxml_cancel_release(cancelled);
    REQUIRE(!events.count);
#if OPENXML_ENABLE_SHEET
    openxml_cell_value_t cells[2]{};
    cells[0].kind = OPENXML_CELL_VALUE_KIND_NUMBER;
    cells[0].number_val = 42;
    cells[1].kind = OPENXML_CELL_VALUE_KIND_BOOL;
    cells[1].bool_val = 1;
    openxml_sheet_matrix_write_req_t req{};
    req.hdr.struct_size = sizeof(req);
    req.sheet_locator = str("sheet:0");
    req.cells.ptr = cells;
    req.cells.elem_stride = sizeof(cells[0]);
    req.cells.len = req.col_count = 2;
    req.row_count = 1;
    openxml_matrix_write_receipt_t receipt{};
    auto write = [&](uint32_t mode) {
        req.exec_mode = mode;
        return openxml_session_cmd_exec(session, nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX,
                                        &req, &receipt, nullptr, nullptr);
    };
    REQUIRE(!write(OPENXML_MATRIX_EXEC_MODE_DRY_RUN));
    REQUIRE(!events.count && receipt.processed == 2 && !receipt.revision);
    cells[1].bool_val = 2;
    REQUIRE(write(OPENXML_MATRIX_EXEC_MODE_ATOMIC) == OPENXML_ERR_INVALID_ARGUMENT);
    REQUIRE(!events.count && !receipt.processed && !receipt.revision);
    const int rc = write(OPENXML_MATRIX_EXEC_MODE_INCREMENTAL);
    REQUIRE(rc == OPENXML_ERR_INVALID_ARGUMENT && receipt.status == rc);
    REQUIRE(receipt.processed == 1 && receipt.failed_index0 == 1 && receipt.revision == 1);
    REQUIRE(events.count == 1 && events.revision == 1 && events.reentered);
    uint64_t size{};
    REQUIRE(!openxml_doc_snapshot(doc, nullptr, 0, &size) && size);
    std::string xml(static_cast<size_t>(size), ' ');
    REQUIRE(!openxml_doc_snapshot(doc, xml.data(), size, &size));
    REQUIRE(xml.find("r=\"A1\"><v>42</v>") != std::string::npos && xml.find("r=\"B1\"") == std::string::npos);
    cells[1].bool_val = 1;
    REQUIRE(!write(OPENXML_MATRIX_EXEC_MODE_ATOMIC));
    REQUIRE(events.count == 2 && events.revision == 2 && events.reentered);
#endif
    openxml_session_release(session);
    openxml_doc_release(doc);
    REQUIRE(check_zero_budgets(env->get()));
    return 0;
}

int test_query_diagnostics_and_publish_budget() {
    openxml_env_options_t limits{};
    limits.hdr.struct_size = sizeof(limits);
    limits.present_bits[0] = UINT64_C(1) << OPENXML_BUDGET_BLOB_LEASES;
    // Smaller than a result node plus its arena, large enough for one error.
    limits.blob_leases = 256;
    openxml_env_t* env{};
    openxml_doc_t* doc{};
    const auto flat = make_flat_docx("Budget");
    REQUIRE(!openxml_env_create(&limits, &env));
    REQUIRE(!openxml_doc_open_flat(env, flat.data(), flat.size(), OPENXML_SESSION_PACKAGE, nullptr, &doc));
    openxml_view_t* view{};
    REQUIRE(!openxml_view_acquire(doc, &view));
    auto fails_in = [&](uint32_t op, const void* request, int expected, unsigned phase) {
        openxml_result_t* result{};
        openxml_error_t* error{};
        const int code = openxml_view_exec(view, op, request, &result, &error);
        openxml_error_detail_t detail{};
        const bool ok = code == expected && !result && error &&
            !openxml_error_detail(error, &detail) && detail.code == code && detail.phase == phase && detail.op_id == op;
        if (error) openxml_error_release(error);
        if (result) openxml_result_release(result);
        return ok;
    };
    openxml_cmd_package_read_part_xml_t read{};
    REQUIRE(fails_in(OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, &read, OPENXML_ERR_ABI_STRUCT_MISMATCH,
                     OPENXML_ERROR_PHASE_PREFLIGHT));
    read.hdr.struct_size = sizeof(read);
    read.part_uri = str("word/missing.xml");
    REQUIRE(fails_in(OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, &read, OPENXML_ERR_STALE_LOCATOR,
                     OPENXML_ERROR_PHASE_EXECUTION));
    read.part_uri = str("word/document.xml");
    REQUIRE(fails_in(OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, &read, OPENXML_ERR_BUDGET_EXCEEDED,
                     OPENXML_ERROR_PHASE_PUBLICATION));
    openxml_view_release(view);

    openxml_session_t* session{};
    REQUIRE(!openxml_session_attach(doc, nullptr, &session));
    const auto sha = get_sha256(session);
    openxml_host_fence_t fence;
    openxml_host_fence_init(&fence);
    openxml_host_fence_set_sha256(&fence, str(sha));
    unsigned calls = 0;
    auto host = [](void* ctx, openxml_session_t*, uint32_t, const void*, uint64_t) -> int32_t {
        ++*static_cast<unsigned*>(ctx);
        return OPENXML_OK;
    };
    openxml_result_t* intent{};
    REQUIRE(openxml_session_publish_patch(session, &fence, host, &calls, nullptr, nullptr, &intent,
                                          nullptr, nullptr) == OPENXML_ERR_BUDGET_EXCEEDED);
    REQUIRE(!intent && !calls);
    REQUIRE(!openxml_session_publish_patch(session, &fence, host, &calls, nullptr, nullptr, nullptr,
                                           nullptr, nullptr) && calls == 1);
    openxml_session_release(session);
    openxml_doc_release(doc);
    REQUIRE(check_zero_budgets(env) && !openxml_env_destroy(env));

    limits.present_bits[0] = UINT64_C(1) << OPENXML_BUDGET_PINNED_VIEWS;
    limits.pinned_views = 0;
    REQUIRE(!openxml_env_create(&limits, &env));
    REQUIRE(!openxml_doc_open_flat(env, flat.data(), flat.size(), OPENXML_SESSION_PACKAGE, nullptr, &doc));
    REQUIRE(!openxml_session_take(doc, nullptr, &session));
    REQUIRE(get_sha256(session) == sha);
    REQUIRE(openxml_session_publish_patch(session, &fence, host, &calls, nullptr, nullptr, nullptr,
                                          nullptr, nullptr) == OPENXML_ERR_VIEW_PIN_BUDGET);
    REQUIRE(calls == 1 && !openxml_session_sync_fence(session, &fence));
    openxml_session_release(session);
    REQUIRE(check_zero_budgets(env) && !openxml_env_destroy(env));
    return 0;
}

int test_permissions_and_dual_factor_fence() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    const std::string zip = make_zip_docx_bytes(env->get(), "Permission Test");
    REQUIRE(!zip.empty());
    openxml_doc_t* doc = nullptr;
    REQUIRE(openxml_doc_open_zip(env->get(), zip.data(), zip.size(), nullptr, &doc) == OPENXML_OK);

    openxml_session_options_t opts;
    openxml_session_options_init(&opts);
    openxml_session_options_set_host(&opts, OPENXML_LIVE_HOST_KIND_WPS_JSAPI, str("host-rev-1"));
    openxml_session_options_set_perms(&opts, OPENXML_SESSION_PERM_ALL,
                                      OPENXML_SESSION_PERM_READ | OPENXML_SESSION_PERM_WRITE | OPENXML_SESSION_PERM_STAGE);
    openxml_session_t* session = nullptr;
    REQUIRE(openxml_session_attach(doc, &opts, &session) == OPENXML_OK);

    // Direct writes on attached doc must be rejected while session holds the claim.
    openxml_tx_t* tx = nullptr;
    REQUIRE(openxml_tx_begin(doc, nullptr, &tx) == OPENXML_ERR_TX_CONFLICT);
    openxml_cmd_package_set_core_properties_t core_req{};
    core_req.hdr.struct_size = sizeof(core_req);
    core_req.present_bits[0] = UINT64_C(1) << 0;
    core_req.title = str("Blocked");
    openxml_edit_receipt_t receipt{};
    REQUIRE(openxml_cmd_exec(doc, nullptr, OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES,
                             &core_req, &receipt, nullptr) == OPENXML_ERR_TX_CONFLICT);

    // Verify 3-way permission intersection excludes RAW_XML because host lacks it.
    openxml_session_info_t info;
    openxml_session_info_init(&info);
    REQUIRE(openxml_session_info(session, &info) == OPENXML_OK);
    REQUIRE(openxml_session_has_perm(&info, OPENXML_SESSION_PERM_READ));
    REQUIRE(openxml_session_has_perm(&info, OPENXML_SESSION_PERM_WRITE));
    REQUIRE(openxml_session_has_perm(&info, OPENXML_SESSION_PERM_STAGE));
    REQUIRE(!openxml_session_has_perm(&info, OPENXML_SESSION_PERM_RAW_XML));

    const std::string sha = get_sha256(session);
    REQUIRE(sha.size() == 64u);

    // Dual-factor fence conflict checks.
    openxml_host_fence_t fence;
    openxml_host_fence_init(&fence);
    openxml_host_fence_set_sha256(&fence, str(sha));
    REQUIRE(openxml_session_check_fence(session, &fence) == OPENXML_ERR_HOST_FENCE_CONFLICT); // missing token
    openxml_host_fence_set_host_token(&fence, str("wrong-token"));
    REQUIRE(openxml_session_check_fence(session, &fence) == OPENXML_ERR_HOST_FENCE_CONFLICT);
    openxml_host_fence_set_host_token(&fence, str("host-rev-1"));
    openxml_host_fence_set_expected_revision(&fence, 99u);
    REQUIRE(openxml_session_check_fence(session, &fence) == OPENXML_ERR_HOST_FENCE_CONFLICT);
    std::string drifted = sha;
    drifted[0] = (drifted[0] == '0') ? '1' : '0';
    openxml_host_fence_set_sha256(&fence, str(drifted));
    openxml_host_fence_set_expected_revision(&fence, 0u);
    REQUIRE(openxml_session_check_fence(session, &fence) == OPENXML_ERR_HOST_FENCE_CONFLICT);

    // Valid fence succeeds.
    openxml_host_fence_set_sha256(&fence, str(sha));
    REQUIRE(openxml_session_check_fence(session, &fence) == OPENXML_OK);

    // Executing write_part_xml fails with READ_ONLY because RAW_XML bit is not granted.
    openxml_cmd_package_write_part_xml_t write_xml_req{};
    write_xml_req.hdr.struct_size = sizeof(write_xml_req);
    write_xml_req.part_uri = str("word/document.xml");
    write_xml_req.xml = str("<w:document/>");
    REQUIRE(openxml_session_cmd_exec(session, &fence, OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML,
                                     &write_xml_req, &receipt, nullptr, nullptr) == OPENXML_ERR_READ_ONLY);

    // Allowed command succeeds with valid fence.
    core_req.title = str("Session Title");
    REQUIRE(openxml_session_cmd_exec(session, &fence, OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES,
                                     &core_req, &receipt, nullptr, nullptr) == OPENXML_OK);
    REQUIRE(receipt.revision == 1u);

    // Restricting host_perms monotonically via sync_fence strips WRITE.
    const std::string sha1 = get_sha256(session);
    openxml_host_fence_t sync_fence;
    openxml_host_fence_init(&sync_fence);
    openxml_host_fence_set_sha256(&sync_fence, str(sha1));
    openxml_host_fence_set_host_token(&sync_fence, str("host-rev-2"));
    openxml_host_fence_set_host_perms(&sync_fence, OPENXML_SESSION_PERM_READ);
    REQUIRE(openxml_session_sync_fence(session, &sync_fence) == OPENXML_OK);

    // Attempting to widen back must remain clamped to READ.
    openxml_host_fence_set_host_perms(&sync_fence, OPENXML_SESSION_PERM_ALL);
    REQUIRE(openxml_session_sync_fence(session, &sync_fence) == OPENXML_OK);
    openxml_session_info_init(&info);
    REQUIRE(openxml_session_info(session, &info) == OPENXML_OK);
    REQUIRE(info.effective_perms == OPENXML_SESSION_PERM_READ);
    REQUIRE(openxml_session_cmd_exec(session, &sync_fence, OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES,
                                     &core_req, &receipt, nullptr, nullptr) == OPENXML_ERR_READ_ONLY);

    // Document-level restrict_writes intersects dynamically.
    REQUIRE(openxml_session_detach(session) == OPENXML_OK);
    openxml_session_release(session);
    REQUIRE(openxml_doc_restrict_writes(doc) == OPENXML_OK);
    openxml_session_options_init(&opts);
    REQUIRE(openxml_session_attach(doc, &opts, &session) == OPENXML_OK);
    openxml_session_info_init(&info);
    REQUIRE(openxml_session_info(session, &info) == OPENXML_OK);
    REQUIRE(info.doc_perms == OPENXML_SESSION_PERM_READ);
    REQUIRE(info.effective_perms == OPENXML_SESSION_PERM_READ);
    openxml_session_release(session);
    openxml_doc_release(doc);
    REQUIRE(check_zero_budgets(env->get()));
    return 0;
}

int test_office_js_fragment_and_wps_package() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);

    // 1) Office.js Word fragment (OPENXML_SESSION_FRAGMENT) via Take.
    const std::string flat = make_flat_docx("Draft Clause");
    openxml_doc_t* frag_doc = nullptr;
    REQUIRE(openxml_doc_open_flat(env->get(), flat.data(), flat.size(),
                                  OPENXML_SESSION_FRAGMENT, nullptr, &frag_doc) == OPENXML_OK);
    openxml_session_options_t opts;
    openxml_session_options_init(&opts);
    openxml_session_options_set_host(&opts, OPENXML_LIVE_HOST_KIND_OFFICE_JS, str("ojs-1"));
    openxml_session_t* frag_session = nullptr;
    REQUIRE(openxml_session_take(frag_doc, &opts, &frag_session) == OPENXML_OK);

    const std::string frag_sha0 = get_sha256(frag_session);
    openxml_host_fence_t frag_fence;
    openxml_host_fence_init(&frag_fence);
    openxml_host_fence_set_sha256(&frag_fence, str(frag_sha0));
    openxml_host_fence_set_host_token(&frag_fence, str("ojs-1"));
    openxml_host_fence_set_expected_revision(&frag_fence, 0u);

#if OPENXML_ENABLE_WORD
    openxml_cmd_word_replace_text_t rep{};
    rep.hdr.struct_size = sizeof(rep);
    rep.present_bits[0] = UINT64_C(1) << 3;
    rep.old = str("Draft Clause");
    rep.replacement = str("Approved Clause");
    openxml_edit_receipt_t rep_rec{};
    REQUIRE(openxml_session_cmd_exec(frag_session, &frag_fence, OPENXML_OP_WORD_TEXT_REPLACE_TEXT,
                                     &rep, &rep_rec, nullptr, nullptr) == OPENXML_OK);
    REQUIRE(rep_rec.revision == 1u);

    openxml_host_fence_set_expected_revision(&frag_fence, 1u);
    openxml_live_patch_info_t pinfo;
    openxml_live_patch_info_init(&pinfo);
    openxml_blob_lease_t* payload = nullptr;
    openxml_result_t* intent = nullptr;
    int apply_calls = 0;
    auto fail_apply = [](void* ctx, openxml_session_t*, uint32_t, const void*, uint64_t) -> int32_t {
        ++(*static_cast<int*>(ctx));
        return OPENXML_ERR_PUBLISH_IO;
    };
    // Failed apply must preserve base anchor for retry.
    REQUIRE(openxml_session_publish_patch(frag_session, &frag_fence, fail_apply, &apply_calls,
                                          &pinfo, &payload, &intent, nullptr, nullptr) == OPENXML_ERR_PUBLISH_IO);
    REQUIRE(apply_calls == 1 && !payload && !intent);

    struct ApplyCtx {
        int calls{};
        uint32_t kind{};
        std::string bytes;
    } actx;
    auto ok_apply = [](void* ctx, openxml_session_t*, uint32_t kind, const void* data, uint64_t len) -> int32_t {
        auto* c = static_cast<ApplyCtx*>(ctx);
        ++c->calls;
        c->kind = kind;
        if (data && len) c->bytes.assign(static_cast<const char*>(data), static_cast<std::size_t>(len));
        return OPENXML_OK;
    };
    REQUIRE(openxml_session_publish_patch(frag_session, &frag_fence, ok_apply, &actx,
                                          &pinfo, &payload, &intent, nullptr, nullptr) == OPENXML_OK);
    REQUIRE(actx.calls == 1);
    REQUIRE(pinfo.patch_kind == OPENXML_LIVE_PATCH_KIND_REPLACE_FRAGMENT_FLAT_OPC);
    REQUIRE(actx.kind == OPENXML_LIVE_PATCH_KIND_REPLACE_FRAGMENT_FLAT_OPC);
    REQUIRE(actx.bytes.find("Approved Clause") != std::string::npos);
    REQUIRE(payload && intent);
    std::string pk;
    REQUIRE(value_find_text(openxml_result_as_value(intent), "patch_kind", pk) && pk == "replace_fragment_flat_opc");
    openxml_blob_release(payload);
    openxml_result_release(intent);

    // After patch applied, re-open returned Flat OPC and validate 0/0/0.
    openxml_doc_t* reopened = nullptr;
    REQUIRE(openxml_doc_open_flat(env->get(), actx.bytes.data(), actx.bytes.size(),
                                  OPENXML_SESSION_FRAGMENT, nullptr, &reopened) == OPENXML_OK);
    openxml_validation_report_t report{};
    REQUIRE(openxml_doc_validate(reopened, nullptr, &report, nullptr, 0, nullptr) == OPENXML_OK);
    REQUIRE(report.introduced == 0u && report.current == 0u);
    openxml_doc_release(reopened);

    // Subsequent publish with updated anchor reports NONE.
    const std::string frag_sha1 = get_sha256(frag_session);
    openxml_host_fence_set_sha256(&frag_fence, str(frag_sha1));
    REQUIRE(openxml_session_publish_patch(frag_session, &frag_fence, nullptr, nullptr,
                                          &pinfo, &payload, &intent, nullptr, nullptr) == OPENXML_OK);
    REQUIRE(pinfo.patch_kind == OPENXML_LIVE_PATCH_KIND_NONE && !payload);
    openxml_result_release(intent);
#endif
    openxml_session_release(frag_session);
    openxml_doc_release(frag_doc);

    // 2) WPS JSAPI ZIP package workflow: single RGB appearance edit emits REPLACE_XML_PARTS.
    const std::string zip = make_zip_docx_bytes(env->get(), "Color Patch", "112233");
    openxml_doc_t* pkg_doc = nullptr;
    REQUIRE(openxml_doc_open_zip(env->get(), zip.data(), zip.size(), nullptr, &pkg_doc) == OPENXML_OK);
    openxml_session_options_init(&opts);
    openxml_session_options_set_host(&opts, OPENXML_LIVE_HOST_KIND_WPS_JSAPI, str("wps-rev-1"));
    openxml_session_t* pkg_session = nullptr;
    REQUIRE(openxml_session_attach(pkg_doc, &opts, &pkg_session) == OPENXML_OK);
    const std::string pkg_sha0 = get_sha256(pkg_session);
    openxml_host_fence_t pkg_fence;
    openxml_host_fence_init(&pkg_fence);
    openxml_host_fence_set_sha256(&pkg_fence, str(pkg_sha0));
    openxml_host_fence_set_host_token(&pkg_fence, str("wps-rev-1"));
    openxml_host_fence_set_expected_revision(&pkg_fence, 0u);

    openxml_view_t* v0 = nullptr;
    REQUIRE(openxml_session_view_acquire(pkg_session, &v0) == OPENXML_OK);
    openxml_blob_lease_t* doc_xml_lease = nullptr;
    const openxml_str_t doc_uri = str("word/document.xml");
    REQUIRE(openxml_view_part(v0, &doc_uri, &doc_xml_lease, nullptr) == OPENXML_OK);
    std::string patched_xml = read_lease(doc_xml_lease);
    openxml_blob_release(doc_xml_lease);
    openxml_view_release(v0);
    const auto pos = patched_xml.find("112233");
    REQUIRE(pos != std::string::npos);
    patched_xml.replace(pos, 6, "445566");

    openxml_cmd_package_write_part_xml_t wp{};
    wp.hdr.struct_size = sizeof(wp);
    wp.part_uri = doc_uri;
    wp.xml = str(patched_xml);
    openxml_edit_receipt_t wp_rec{};
    REQUIRE(openxml_session_cmd_exec(pkg_session, &pkg_fence, OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML,
                                     &wp, &wp_rec, nullptr, nullptr) == OPENXML_OK);
    REQUIRE(wp_rec.revision == 1u);

    openxml_host_fence_set_expected_revision(&pkg_fence, 1u);
    openxml_live_patch_info_t wp_info;
    openxml_live_patch_info_init(&wp_info);
    openxml_blob_lease_t* wp_payload = nullptr;
    openxml_result_t* wp_intent = nullptr;
    REQUIRE(openxml_session_publish_patch(pkg_session, &pkg_fence, nullptr, nullptr,
                                          &wp_info, &wp_payload, &wp_intent, nullptr, nullptr) == OPENXML_OK);
    REQUIRE(wp_info.patch_kind == OPENXML_LIVE_PATCH_KIND_REPLACE_XML_PARTS);
    REQUIRE(wp_info.changed_part_count == 1u);
    REQUIRE(wp_payload && wp_intent);
    const std::string part_bytes = read_lease(wp_payload);
    REQUIRE(part_bytes.find("445566") != std::string::npos);
    openxml_blob_release(wp_payload);
    openxml_result_release(wp_intent);

    openxml_session_release(pkg_session);
    openxml_doc_release(pkg_doc);
    REQUIRE(check_zero_budgets(env->get()));
    return 0;
}

#if !defined(__wasm__)
int test_lock_free_callback_reentrancy() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    const std::string flat = make_flat_docx("Lock Free");
    openxml_doc_t* doc = nullptr;
    REQUIRE(openxml_doc_open_flat(env->get(), flat.data(), flat.size(),
                                  OPENXML_SESSION_FRAGMENT, nullptr, &doc) == OPENXML_OK);
    openxml_session_options_t opts;
    openxml_session_options_init(&opts);
    openxml_session_t* session = nullptr;
    REQUIRE(openxml_session_take(doc, &opts, &session) == OPENXML_OK);
    const std::string sha = get_sha256(session);
    openxml_host_fence_t fence;
    openxml_host_fence_init(&fence);
    openxml_host_fence_set_sha256(&fence, str(sha));

    struct SyncState {
        std::mutex mu;
        std::condition_variable cv;
        bool entered{};
        bool peer_done{};
        bool reentrant_ok{};
        bool peer_ok{};
    } sync;

    std::thread peer;
    auto apply = [](void* ctx, openxml_session_t* s, uint32_t, const void*, uint64_t) -> int32_t {
        auto* st = static_cast<SyncState*>(ctx);
        // Re-enter session APIs directly on the callback thread.
        openxml_session_info_t info;
        openxml_session_info_init(&info);
        openxml_view_t* v = nullptr;
        char digest[65]{};
        if (openxml_session_info(s, &info) == OPENXML_OK &&
            openxml_session_view_acquire(s, &v) == OPENXML_OK &&
            openxml_session_canonical_sha256(s, digest, sizeof(digest)) == OPENXML_OK) {
            openxml_view_release(v);
            st->reentrant_ok = true;
        }
        {
            std::lock_guard lock(st->mu);
            st->entered = true;
        }
        st->cv.notify_all();
        // Wait for the background thread to complete session reads while paused here.
        std::unique_lock lock(st->mu);
        if (!st->cv.wait_for(lock, std::chrono::seconds(5), [&] { return st->peer_done; })) {
            return OPENXML_ERR_TX_CONFLICT;
        }
        return OPENXML_OK;
    };

    peer = std::thread([&] {
        std::unique_lock lock(sync.mu);
        if (!sync.cv.wait_for(lock, std::chrono::seconds(5), [&] { return sync.entered; })) return;
        lock.unlock();
        openxml_session_info_t info;
        openxml_session_info_init(&info);
        openxml_view_t* v = nullptr;
        const bool ok = openxml_session_info(session, &info) == OPENXML_OK &&
                        openxml_session_view_acquire(session, &v) == OPENXML_OK;
        if (v) openxml_view_release(v);
        lock.lock();
        sync.peer_ok = ok;
        sync.peer_done = true;
        sync.cv.notify_all();
    });

    openxml_live_patch_info_t info;
    openxml_live_patch_info_init(&info);
    REQUIRE(openxml_session_publish_patch(session, &fence, apply, &sync,
                                          &info, nullptr, nullptr, nullptr, nullptr) == OPENXML_OK);
    peer.join();
    REQUIRE(sync.reentrant_ok && sync.peer_ok);
    openxml_session_release(session);
    openxml_doc_release(doc);
    REQUIRE(check_zero_budgets(env->get()));
    return 0;
}
#endif

int test_patch_intent_command_and_protocol() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    const std::string flat = make_flat_docx("Intent Op");
    openxml_doc_t* doc = nullptr;
    REQUIRE(openxml_doc_open_flat(env->get(), flat.data(), flat.size(),
                                  OPENXML_SESSION_FRAGMENT, nullptr, &doc) == OPENXML_OK);
    openxml_session_options_t opts;
    openxml_session_options_init(&opts);
    openxml_session_t* session = nullptr;
    REQUIRE(openxml_session_attach(doc, &opts, &session) == OPENXML_OK);
    const std::string sha = get_sha256(session);
    REQUIRE(sha.size() == 64u);
    openxml_session_release(session);

    openxml_view_t* view = nullptr;
    REQUIRE(openxml_view_acquire(doc, &view) == OPENXML_OK);
    openxml_cmd_package_patch_intent_t req{};
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = UINT64_C(1) << 0;
    req.host_token = str("h-token");
    req.expected_revision = 0u;
    req.selection_hash = str(sha);

    openxml_result_t* res = nullptr;
    REQUIRE(openxml_package_live_patch_intent(view, &req, &res, nullptr) == OPENXML_OK);
    std::string kind, target_sha;
    int64_t base_rev = -1;
    const auto* val = openxml_result_as_value(res);
    REQUIRE(value_find_text(val, "patch_kind", kind) && kind == "none");
    REQUIRE(value_find_text(val, "target_canonical_sha256", target_sha) && target_sha == sha);
    REQUIRE(value_find_int(val, "base_revision", base_rev) && base_rev == 0);
    openxml_result_release(res);

    // Drifted hash rejects with OPENXML_ERR_HOST_FENCE_CONFLICT (2003).
    std::string bad_sha = sha;
    bad_sha[63] = (bad_sha[63] == '0') ? '1' : '0';
    req.selection_hash = str(bad_sha);
    REQUIRE(openxml_package_live_patch_intent(view, &req, &res, nullptr) == OPENXML_ERR_HOST_FENCE_CONFLICT);
    REQUIRE(!res);

#ifdef TEST_PROTOCOL
    const std::string json_req = std::string(R"({"host_token":"h-token","expected_revision":0,"selection_hash":")") +
                                 sha + R"("})";
    for (auto format : {openxml::protocol::Encoding::Json,
                        openxml::protocol::Encoding::Cbor,
                        openxml::protocol::Encoding::MsgPack}) {
        auto wire = openxml::protocol::transcode(openxml::protocol::Encoding::Json, format, json_req);
        REQUIRE(wire);
        openxml_result_t* pres = nullptr;
        openxml_error_t* perr = nullptr;
        REQUIRE(openxml::protocol::execute(doc, view, "package.patch_intent", format, *wire, &pres, &perr) == OPENXML_OK);
        REQUIRE(pres && !perr);
        std::string pkind, psha;
        REQUIRE(value_find_text(openxml_result_as_value(pres), "patch_kind", pkind) && pkind == "none");
        REQUIRE(value_find_text(openxml_result_as_value(pres), "target_canonical_sha256", psha) && psha == sha);
        openxml_result_release(pres);
    }
#endif

    openxml_view_release(view);
    openxml_doc_release(doc);
    REQUIRE(check_zero_budgets(env->get()));
    return 0;
}

} // namespace

#if !defined(__wasm__)
int test_concurrent_fence_exclusivity() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    const std::string flat = make_flat_docx("Fence Race");
    openxml_doc_t* doc = nullptr;
    // Without Word, race two package metadata edits under the same host fence.
    const auto mode = OPENXML_ENABLE_WORD ? OPENXML_SESSION_FRAGMENT : OPENXML_SESSION_PACKAGE;
    REQUIRE(openxml_doc_open_flat(env->get(), flat.data(), flat.size(), mode, nullptr, &doc) == OPENXML_OK);
    struct EventLog {
        std::mutex mu;
        std::vector<uint64_t> revs;
    } log;
    openxml_session_options_t opts;
    openxml_session_options_init(&opts);
    opts.present_bits[0] |= (UINT64_C(1) << 2) | (UINT64_C(1) << 3);
    opts.event_callback = [](void* ctx, openxml_session_t*, uint32_t kind, uint64_t rev) {
        if (kind == OPENXML_LIVE_EVENT_KIND_COMMITTED) {
            auto* l = static_cast<EventLog*>(ctx);
            std::lock_guard g(l->mu);
            l->revs.push_back(rev);
        }
    };
    opts.event_context = &log;
    openxml_session_t* session = nullptr;
    REQUIRE(openxml_session_take(doc, &opts, &session) == OPENXML_OK);

    const std::string sha = get_sha256(session);
    openxml_host_fence_t fence;
    openxml_host_fence_init(&fence);
    openxml_host_fence_set_sha256(&fence, str(sha));
    openxml_host_fence_set_expected_revision(&fence, 0u);

    std::mutex mu;
    std::condition_variable cv;
    int ready = 0;
    bool go = false;
    int32_t rcs[2]{-1, -1};
    uint64_t receipt_revs[2]{99, 99};

    auto worker = [&](int idx, const char* label) {
#if OPENXML_ENABLE_WORD
        constexpr auto op = OPENXML_OP_WORD_TEXT_REPLACE_TEXT;
        openxml_cmd_word_replace_text_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = UINT64_C(1) << 3;
        req.old = str("Fence Race");
        req.replacement = str(label);
#else
        constexpr auto op = OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES;
        openxml_cmd_package_set_core_properties_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = 1u;
        req.title = str(label);
#endif
        openxml_edit_receipt_t rcpt{};
        {
            std::unique_lock lk(mu);
            ++ready;
            cv.notify_all();
            cv.wait(lk, [&] { return go; });
        }
        rcs[idx] = openxml_session_cmd_exec(session, &fence, op, &req, &rcpt, nullptr, nullptr);
        receipt_revs[idx] = rcpt.revision;
    };

    std::thread t0(worker, 0, "race-0");
    std::thread t1(worker, 1, "race-1");
    {
        std::unique_lock lk(mu);
        cv.wait(lk, [&] { return ready == 2; });
        go = true;
    }
    cv.notify_all();
    t0.join();
    t1.join();

    const int ok_count = (rcs[0] == OPENXML_OK ? 1 : 0) + (rcs[1] == OPENXML_OK ? 1 : 0);
    const int conflict_count = (rcs[0] == OPENXML_ERR_HOST_FENCE_CONFLICT ? 1 : 0) +
                               (rcs[1] == OPENXML_ERR_HOST_FENCE_CONFLICT ? 1 : 0);
    REQUIRE(ok_count == 1 && conflict_count == 1);
    const uint64_t win_rev = rcs[0] == OPENXML_OK ? receipt_revs[0] : receipt_revs[1];
    openxml_session_info_t info;
    openxml_session_info_init(&info);
    REQUIRE(openxml_session_info(session, &info) == OPENXML_OK);
    REQUIRE(info.doc_revision == 1u && win_rev == 1u);
    REQUIRE(log.revs.size() == 1u && log.revs[0] == win_rev);

    openxml_session_release(session);
    openxml_doc_release(doc);
    REQUIRE(check_zero_budgets(env->get()));
    return 0;
}
#endif

int test_live_session() {
#if !defined(__wasm__)
#ifdef OPENXML_HANDLE_PROBES
    if (test_release_during_query()) return 1;
#endif
    for (auto action : {WhileApplying::Complete, WhileApplying::Detach,
                        WhileApplying::ReleaseSession, WhileApplying::ReleaseDoc})
        if (test_inflight_publish(action)) return 1;
    if (test_take_attach_races()) return 1;
    if (test_weak_attach_anti_uaf()) return 1;
    if (test_concurrent_fence_exclusivity()) return 1;
#endif
    if (test_history_window(false) || test_history_window(true)) return 1;
    if (test_commit_outcomes()) return 1;
    if (test_query_diagnostics_and_publish_budget()) return 1;
    if (test_permissions_and_dual_factor_fence()) return 1;
    if (test_office_js_fragment_and_wps_package()) return 1;
#if !defined(__wasm__)
    if (test_lock_free_callback_reentrancy()) return 1;
#endif
    if (test_patch_intent_command_and_protocol()) return 1;
    return 0;
}
