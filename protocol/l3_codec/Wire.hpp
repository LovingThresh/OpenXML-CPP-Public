#pragma once
#include "Protocol.hpp"
#include "JsonValue.hpp"

namespace openxml::protocol {
using Value = JsonValue;
std::expected<Value, int> parse(Encoding, std::string_view);
std::string encode(Encoding, const Value&);

// The generated decoder owns all borrowed request data through this call.
struct Invocation {
    const openxml_operation_info_t& op;
    openxml_doc_t* doc{};
    const openxml_view_t* view{};
    void* out{};
    openxml_error_t** error{};
    bool validate_only{};
    bool* file_published{};

    template<class T> int run(const T& req, bool writes_file = false) const {
        if (validate_only) return openxml_cmd_validate(op.op_id, &req, sizeof(req));
        if (op.mutates) return openxml_cmd_exec(doc, nullptr, op.op_id, &req, out, error);
        const int rc = openxml_view_exec(view, op.op_id, &req, static_cast<openxml_result_t**>(out), error);
        if (file_published) *file_published = writes_file && rc == OPENXML_OK;
        return rc;
    }
};

int dispatch(const Invocation&, Encoding, std::string_view);
Value receipt(const openxml_edit_receipt_t&);
Value receipt(const openxml_matrix_write_receipt_t&);
Value receipt(const openxml_resolved_run_style_t&);
Value receipt(const openxml_result_view_t&);
} // namespace openxml::protocol
