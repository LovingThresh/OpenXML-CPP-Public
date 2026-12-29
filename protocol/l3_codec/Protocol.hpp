#pragma once
#include <openxml/c/openxml_abi.h>
#include <expected>
#include <string>
#include <string_view>

namespace openxml::protocol {
enum class Encoding { Json, Cbor, MsgPack };
enum class Catalog { Agent, Mcp };

// Payloads are length-delimited, including binary data and embedded zero bytes.
// The operation name is the IDL wire_name, separate from the argument object.
int validate(std::string_view op, Encoding format, std::string_view payload);
int execute(openxml_doc_t*, const openxml_view_t*, std::string_view op, Encoding format,
            std::string_view payload, void* out, openxml_error_t** error = nullptr);
// JSON shorthand. Supply the corresponding C receipt or an openxml_result_t**.
// Release returned result and error handles with the matching C release function.
int execute(openxml_doc_t*, const openxml_view_t*, std::string_view op, std::string_view json, void* out);

struct EncodedOutcome {
    int code{};
    bool committed{};
    bool response_fallback{};
    bool is_matrix{};
    bool file_published{};
    uint64_t revision{};
    openxml_edit_receipt_t edit_receipt{};
    openxml_matrix_write_receipt_t matrix_receipt{};
    std::string response;
};

// Return the command status and encode the result or diagnostic in the input format.
int execute_encoded(openxml_doc_t*, const openxml_view_t*, std::string_view op, Encoding format,
                    std::string_view payload, std::string& response);

// Execute with pre-reserved response space and zero-alloc receipt fallback after commit.
EncodedOutcome execute_encoded_detailed(openxml_doc_t*, const openxml_view_t*, std::string_view op,
                                        Encoding format, std::string_view payload);

// Format a minimal valid envelope containing the committed receipt without heap allocation.
bool format_committed_fallback(Encoding format, const EncodedOutcome& outcome,
                               char* dst, size_t cap, size_t& out_len) noexcept;
bool format_committed_fallback(Encoding format, int code, bool is_matrix,
                               const openxml_edit_receipt_t& edit,
                               const openxml_matrix_write_receipt_t& matrix,
                               char* dst, size_t cap, size_t& out_len) noexcept;

namespace testing {
enum class AllocFault { None, BeforeDispatch, EncodeReply, CopyOut, AfterReserve };
void set_alloc_fault_for_test(AllocFault fault) noexcept;
AllocFault get_alloc_fault_for_test() noexcept;
} // namespace testing

// Agent discovery includes validation-only commands. MCP lists executable tools.
// Match all, a domain wildcard (word.*), or an exact wire or legacy name.
std::string catalog(Catalog kind, Encoding format = Encoding::Json, std::string_view pattern = "*");
std::expected<std::string, int> transcode(Encoding from, Encoding to, std::string_view payload);
} // namespace openxml::protocol
