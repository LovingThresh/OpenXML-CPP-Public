#include "Protocol.hpp"
#include "omml_builder.hpp"

#include <cstdio>
#include <cstring>
#include <string_view>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "math protocol:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

static openxml_str_t cstr(std::string_view s) {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

extern "C" int compare_word_math(openxml_env_t* env, const char* source, const void* data, uint64_t size) {
    using namespace openxml::protocol;
    const std::string_view c_bytes(static_cast<const char*>(data), static_cast<size_t>(size));

    // Verify C++23 OmmlBuilder produces byte-identical Flat OPC output to C11 builder.
    {
        openxml_doc_t* cpp_doc{};
        CHECK(!openxml_doc_open_flat(env, source, std::strlen(source), 0, nullptr, &cpp_doc));
        auto send = [&](const openxml::OmmlBuilder& b, uint64_t rev) -> bool {
            if (!b.balanced()) return false;
            auto tree = b.tree();
            openxml_cmd_word_insert_omml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.anchor_locator = cstr("p:0");
            req.tree = &tree;
            req.insert_position = OPENXML_INSERT_POS_AFTER;
            openxml_edit_receipt_t receipt{};
            return !openxml_word_math_insert_omml(cpp_doc, nullptr, &req, &receipt, nullptr) &&
                   receipt.changed == 1 && receipt.revision == rev;
        };

        openxml::OmmlBuilder quad(OPENXML_OMML_DISPLAY_MODE_DISPLAY);
        quad.run(OPENXML_OMML_SLOT_ROLE_BODY, "x=")
            .begin_frac(OPENXML_OMML_SLOT_ROLE_BODY, OPENXML_OMML_FRAC_TYPE_BAR)
            .run(OPENXML_OMML_SLOT_ROLE_NUM, "-b\xC2\xB1")
            .begin_rad(OPENXML_OMML_SLOT_ROLE_NUM, true)
            .begin_sup(OPENXML_OMML_SLOT_ROLE_RAD_E)
            .run(OPENXML_OMML_SLOT_ROLE_BASE, "b")
            .run(OPENXML_OMML_SLOT_ROLE_SUP, "2")
            .end()
            .run(OPENXML_OMML_SLOT_ROLE_RAD_E, "-4ac")
            .end()
            .run(OPENXML_OMML_SLOT_ROLE_DEN, "2a")
            .end();
        CHECK(send(quad, 1));

        openxml::OmmlBuilder mat(OPENXML_OMML_DISPLAY_MODE_DISPLAY);
        mat.begin_delimiter(OPENXML_OMML_SLOT_ROLE_BODY, '[', ']', true)
            .begin_matrix(OPENXML_OMML_SLOT_ROLE_BODY, 2, 2)
            .run(OPENXML_OMML_SLOT_ROLE_BODY, "a")
            .run(OPENXML_OMML_SLOT_ROLE_BODY, "b")
            .run(OPENXML_OMML_SLOT_ROLE_BODY, "c")
            .run(OPENXML_OMML_SLOT_ROLE_BODY, "d")
            .end()
            .end();
        CHECK(send(mat, 2));

        openxml::OmmlBuilder integ(OPENXML_OMML_DISPLAY_MODE_DISPLAY);
        integ.begin_nary(OPENXML_OMML_SLOT_ROLE_BODY, 0x222Bu, true)
            .run(OPENXML_OMML_SLOT_ROLE_SUB, "0")
            .run(OPENXML_OMML_SLOT_ROLE_SUP, "1")
            .run(OPENXML_OMML_SLOT_ROLE_BODY, "x^2 dx")
            .end();
        CHECK(send(integ, 3));

        openxml::OmmlBuilder lim(OPENXML_OMML_DISPLAY_MODE_INLINE);
        lim.begin_lim_low(OPENXML_OMML_SLOT_ROLE_BODY)
            .run(OPENXML_OMML_SLOT_ROLE_BASE, "lim")
            .run(OPENXML_OMML_SLOT_ROLE_LIM, "x\xE2\x86\x92""a")
            .end();
        CHECK(send(lim, 4));

        openxml_blob_lease_t* flat{};
        const void* bytes{};
        uint64_t n{};
        CHECK(!openxml_doc_save_flat(cpp_doc, &flat, nullptr));
        CHECK(!openxml_blob_data(flat, &bytes, &n));
        CHECK(c_bytes == std::string_view(static_cast<const char*>(bytes), static_cast<size_t>(n)));
        openxml_blob_release(flat);
        openxml_doc_release(cpp_doc);
    }

    // Verify JSON (nested root sugar), CBOR and MsgPack parity + word.inspect_omml AST output.
    const std::string_view quad_sugar =
        R"({"anchor_locator":"p:0","insert_position":"AFTER","tree":{"display_mode":"DISPLAY","props_pool":[{"frac_type":"BAR"},{"rad_hide_deg":true}],"root":{"kind":"ROOT","role":"NONE","children":[{"kind":"RUN","role":"BODY","text":"x="},{"kind":"FRAC","role":"BODY","props_idx":0,"children":[{"kind":"RUN","role":"NUM","text":"-b±"},{"kind":"RAD","role":"NUM","props_idx":1,"children":[{"kind":"SUP","role":"RAD_E","children":[{"kind":"RUN","role":"BASE","text":"b"},{"kind":"RUN","role":"SUP","text":"2"}]},{"kind":"RUN","role":"RAD_E","text":"-4ac"}]},{"kind":"RUN","role":"DEN","text":"2a"}]}]}}})";
    const std::string_view mat_sugar =
        R"({"anchor_locator":"p:0","insert_position":"AFTER","tree":{"display_mode":"DISPLAY","props_pool":[{"begin_char_utf32":91,"end_char_utf32":93,"delim_grow":true},{"matrix_rows":2,"matrix_cols":2}],"root":{"kind":"ROOT","role":"NONE","children":[{"kind":"DELIMITER","role":"BODY","props_idx":0,"children":[{"kind":"MATRIX","role":"BODY","props_idx":1,"children":[{"kind":"RUN","role":"BODY","text":"a"},{"kind":"RUN","role":"BODY","text":"b"},{"kind":"RUN","role":"BODY","text":"c"},{"kind":"RUN","role":"BODY","text":"d"}]}]}]}}})";
    const std::string_view integ_sugar =
        R"({"anchor_locator":"p:0","insert_position":"AFTER","tree":{"display_mode":"DISPLAY","props_pool":[{"begin_char_utf32":8747,"delim_grow":true}],"root":{"kind":"ROOT","role":"NONE","children":[{"kind":"NARY","role":"BODY","props_idx":0,"children":[{"kind":"RUN","role":"SUB","text":"0"},{"kind":"RUN","role":"SUP","text":"1"},{"kind":"RUN","role":"BODY","text":"x^2 dx"}]}]}}})";
    const std::string_view lim_sugar =
        R"({"anchor_locator":"p:0","insert_position":"AFTER","tree":{"display_mode":"INLINE","root":{"kind":"ROOT","role":"NONE","children":[{"kind":"LIM_LOW","role":"BODY","children":[{"kind":"RUN","role":"BASE","text":"lim"},{"kind":"RUN","role":"LIM","text":"x→a"}]}]}}})";

    for (auto format : {Encoding::Json, Encoding::Cbor, Encoding::MsgPack}) {
        openxml_doc_t* doc{};
        CHECK(!openxml_doc_open_flat(env, source, std::strlen(source), 0, nullptr, &doc));
        auto apply = [&](std::string_view body, uint64_t rev) {
            auto encoded = transcode(Encoding::Json, format, body);
            openxml_edit_receipt_t receipt{};
            return encoded && !execute(doc, nullptr, "word.insert_omml", format, *encoded, &receipt) &&
                   receipt.revision == rev && receipt.changed == 1;
        };
        CHECK(apply(quad_sugar, 1));
        CHECK(apply(mat_sugar, 2));
        CHECK(apply(integ_sugar, 3));
        CHECK(apply(lim_sugar, 4));

        openxml_blob_lease_t* flat{};
        const void* bytes{};
        uint64_t n{};
        CHECK(!openxml_doc_save_flat(doc, &flat, nullptr));
        CHECK(!openxml_blob_data(flat, &bytes, &n));
        CHECK(c_bytes == std::string_view(static_cast<const char*>(bytes), static_cast<size_t>(n)));
        openxml_blob_release(flat);

        openxml_view_t* view{};
        CHECK(!openxml_view_acquire(doc, &view));
        auto qenc = transcode(Encoding::Json, format, R"({"anchor_locator":"document"})");
        std::string resp;
        CHECK(qenc && !execute_encoded(nullptr, view, "word.inspect_omml", format, *qenc, resp));
        if (format == Encoding::Json) {
            CHECK(resp.find("\"count\":4") != std::string::npos);
            CHECK(resp.find("\"NARY\"") != std::string::npos);
            CHECK(resp.find("\"MATRIX\"") != std::string::npos);
            CHECK(resp.find("\"LIM_LOW\"") != std::string::npos);
        }
        openxml_view_release(view);
        openxml_doc_release(doc);
    }
    return 0;
}
