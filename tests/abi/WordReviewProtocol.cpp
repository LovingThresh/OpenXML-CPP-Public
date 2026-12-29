#include "Protocol.hpp"
#include <cstdio>
#include <cstring>
#include <string_view>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "review protocol:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

extern "C" int compare_word_review(openxml_env_t* env, const char* source, const void* data, uint64_t size) {
    using namespace openxml::protocol;
    const std::string_view c_bytes(static_cast<const char*>(data), static_cast<size_t>(size));
    for (auto format : {Encoding::Json, Encoding::Cbor, Encoding::MsgPack}) {
        openxml_doc_t* doc{};
        CHECK(!openxml_doc_open_flat(env, source, std::strlen(source), 0, nullptr, &doc));
        auto apply = [&](std::string_view op, std::string_view body, uint64_t revision, uint32_t changed = 1) {
            auto encoded = transcode(Encoding::Json, format, body);
            openxml_edit_receipt_t receipt{};
            return encoded && !execute(doc, nullptr, op, format, *encoded, &receipt) &&
                   receipt.revision == revision && receipt.changed == changed;
        };
        CHECK(apply("word.add_comment",
                    R"({"block_id":"p:0","quote":"Contract","text":"Verify governing law.","author":"Alice","initials":"AL","timestamp_utc":"2026-12-24T10:00:00Z","start_offset":0,"end_offset":8})",
                    1));
        CHECK(apply("word.manage_comments",
                    R"({"action":"reply","comment_id":"0","text":"Confirmed Delaware law.","author":"Bob","initials":"BO","timestamp_utc":"2026-12-24T10:05:00Z"})",
                    2));
        CHECK(apply("word.manage_comments",
                    R"({"action":"set_done","comment_id":"0","done":true})",
                    3));
        CHECK(apply("word.manage_comments",
                    R"({"action":"edit","comment_id":"0","text":"Verify Delaware law."})",
                    4));
        CHECK(apply("word.manage_comments", R"({"action":"list"})", 4, 2));
        CHECK(apply("word.add_document_task",
                    R"({"comment_id":"0","assignee":"Bob","due_utc":"2026-12-31T17:00:00Z"})",
                    5));
        CHECK(apply("word.update_document_task",
                    R"({"task_id":"{12345678-1234-5678-9ABC-000000000001}","assignee":"Carol","done":true})",
                    6));
        CHECK(apply("word.set_track_revisions", R"({"enabled":true})", 7));
        CHECK(apply("word.set_track_revisions", R"({"enabled":true})", 7, 0));
        CHECK(apply("word.manage_revisions", R"({"action":"accept_one","revision_id":"10"})", 8));
        CHECK(apply("word.manage_revisions", R"({"action":"reject_one","revision_id":"11"})", 9));
        CHECK(apply("word.protect_document", R"({"kind":"forms","enforce":true,"allow_formatting":true})", 10));
        openxml_blob_lease_t* flat{};
        const void* bytes{};
        uint64_t n{};
        CHECK(!openxml_doc_save_flat(doc, &flat, nullptr));
        CHECK(!openxml_blob_data(flat, &bytes, &n));
        const std::string_view wire(static_cast<const char*>(bytes), static_cast<size_t>(n));
        // Only the current UTC timestamp inside update_document_task may tick by a second.
        CHECK(wire.find("Verify Delaware law.") != std::string_view::npos);
        CHECK(wire.find("Confirmed Delaware law.") != std::string_view::npos);
        CHECK(wire.find("w15:paraIdParent=") != std::string_view::npos);
        CHECK(wire.find("w15:done=\"1\"") != std::string_view::npos);
        CHECK(wire.find("w16cid:commentsIds") != std::string_view::npos);
        CHECK(wire.find("w16cex:commentsExtensible") != std::string_view::npos);
        CHECK(wire.find("tasks.xml") != std::string_view::npos);
        CHECK(wire.find("percentComplete=\"100\"") != std::string_view::npos);
        CHECK(wire.find("dueDate=\"2026-12-31T17:00:00Z\"") != std::string_view::npos);
        CHECK(wire.find("w:edit=\"forms\"") != std::string_view::npos);
        CHECK(wire.find("alpha") != std::string_view::npos);
        CHECK(wire.find(" beta") != std::string_view::npos);
        CHECK(wire.find("delText") == std::string_view::npos);
        CHECK(c_bytes.size() == wire.size());
        openxml_blob_release(flat);
        openxml_doc_release(doc);
    }
    return 0;
}
