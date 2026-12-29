#include <openxml/fluent/Environment.hpp>
#include "Protocol.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (!data || size < 1) {
        return 0;
    }
    const uint8_t selector = data[0] % 4;
    const auto format = static_cast<openxml::protocol::Encoding>((data[0] / 4) % 3);
    const std::string_view payload(reinterpret_cast<const char*>(data + 1), size - 1);

    openxml_env_options_t opts{};
    opts.hdr.struct_size = sizeof(opts);
    opts.present_bits[0] = (UINT64_C(1) << 7) - 1;
    opts.shared_baseline = 4u << 20;
    opts.private_chunks = 4u << 20;
    opts.undo = 2u << 20;
    opts.staging = 8u << 20;
    opts.decompress = 4u << 20;
    opts.pinned_views = 2u << 20;
    opts.blob_leases = 4u << 20;

    auto env = openxml::fluent::environment(&opts);
    if (!env) {
        return 0;
    }
    auto doc = openxml::fluent::document(*env);
    if (!doc) {
        return 0;
    }

    switch (selector) {
#if OPENXML_ENABLE_WORD
        case 0: {
            openxml_edit_receipt_t receipt{};
            (void)openxml::protocol::execute(doc->get(), nullptr, "word.insert_table_columns", format, payload, &receipt);
            break;
        }
        case 1: {
            openxml_edit_receipt_t receipt{};
            (void)openxml::protocol::execute(doc->get(), nullptr, "word.insert_omml", format, payload, &receipt);
            break;
        }
        case 3: {
            openxml_view_t* view = nullptr;
            if (openxml_view_acquire(doc->get(), &view) == OPENXML_OK) {
                openxml_result_t* result = nullptr;
                if (openxml::protocol::execute(nullptr, view, "word.styles.inspect", format, payload, &result) == OPENXML_OK) {
                    openxml_result_release(result);
                }
                openxml_view_release(view);
            }
            break;
        }
#endif
#if OPENXML_ENABLE_SHEET
        case 2: {
            openxml_matrix_write_receipt_t receipt{};
            (void)openxml::protocol::execute(doc->get(), nullptr, "sheet.cells.write_matrix", format, payload, &receipt);
            break;
        }
#endif
        default:
            break;
    }
    return 0;
}
