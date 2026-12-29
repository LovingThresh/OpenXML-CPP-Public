# OpenXML-CPP C ABI v4 IDL and Binary Layout Specification

**[English](c-abi-idl-spec.md) | [简体中文](c-abi-idl-spec.zh-CN.md)**

> The single-boundary build uses `spec/openxml_v4.idl.yaml`.
> **Current baseline**: `OpenXML::C` C ABI `0x00040000`, generated from `spec/openxml_v4.idl.yaml`.

---

## 1. Cross-Architecture Alignment Core (`openxml_abi.h`)

Pointer-bearing primitives apply 8-byte alignment (`_Alignas(8)` / `alignas(8)`) and append an explicit unread 4-byte `_ptr_pad` field on 32-bit targets (Wasm32). Every struct therefore shares identical `sizeof`, `alignof`, and field offsets across **x64 (Win/SysV), Arm64, LoongArch64, and Wasm32** with zero `-Wpadded` warnings.

```c
#if UINTPTR_MAX == 0xFFFFFFFFu
  #define OPENXML_PTR_FIELD(type, name) OPENXML_ALIGN8 type name; uint32_t _ptr_pad_##name
#else
  #define OPENXML_PTR_FIELD(type, name) OPENXML_ALIGN8 type name
#endif

typedef enum openxml_tribool_t {
    OPENXML_TRIBOOL_UNSET = 0,
    OPENXML_TRIBOOL_NO    = 1,
    OPENXML_TRIBOOL_YES   = 2
} openxml_tribool_t;

typedef struct openxml_hdr_t {
    uint32_t struct_size; /* caller sizeof(*req) */
    uint16_t abi_minor;   /* compile-time OPENXML_ABI_MINOR */
    uint16_t flags;       /* must be 0 in v4.0 */
} openxml_hdr_t; /* 8B */

typedef struct openxml_str_t {
    OPENXML_PTR_FIELD(const char*, ptr); /* off 0..7 */
    uint32_t byte_len;                   /* off 8..11 */
    uint32_t reserved;                   /* off 12..15, must be 0 */
} openxml_str_t; /* 16B, align=8 */
```

---

## 2. Operation catalog and checked dispatch

The compiler reads [the v4 IDL](../../spec/openxml_v4.idl.yaml) and generates **201** C11 request types and typed inline entry points (173 legacy names and 28 additions), exposing **114** pure-C exported symbols in `engine/c_api/generated/exports.def`. Run `python3 tools/idl_compiler.py --check` to detect drift.

1. Enumerate indices from zero up to `openxml_operation_count() - 1`. The immutable records returned by `openxml_operation_at(index)` are sorted by ID and borrowed for the lifetime of the library. An out-of-range index returns null. Persist the ID, since indices may move.
2. Zero-initialize a request, set `hdr.struct_size = sizeof(request)` and set each documented presence bit for a supplied field. Bit `n` uses word `n / 64` and shift `n % 64`. Keep pointed-to data readable throughout the call. Extensible records may be referenced by pointer or strided slice. The IDL compiler rejects by-value nesting.
3. `openxml_cmd_validate(id, &request, sizeof(request))` checks the request without opening a document. The length bounds the outer record. Callers own the backing storage for strings, slices and nested pointers. Validation does not resolve a locator or guarantee execution. For generic trees, store nodes in preorder with root parent `UINT32_MAX`. Only object children carry keys. Offsets and lengths refer to UTF-8 bytes in the shared pool.
4. Check `available` before calling a typed wrapper. Writes use `openxml_cmd_exec` and a receipt. Class C queries use `openxml_view_exec` on a pinned view. Release successful query results with `openxml_result_release`. A disabled domain returns `OPENXML_ERR_FEATURE_DISABLED`. A valid request without a handler returns `OPENXML_ERR_UNSUPPORTED_REQUIRED` and leaves the revision unchanged.

All **201** kernel operations across Package, Word, Spreadsheet, and Presentation are wired in the single-boundary build and verified via pure-C and `OpenXML::Protocol` (JSON/CBOR/MessagePack) parity checks.

### Optional protocol adapter

Set `OPENXML_BUILD_PROTOCOL=ON` to build and install the C++23 static target `OpenXML::Protocol`. Its only OpenXML dependency is `OpenXML::C`. The default OFF build omits this target. The installed header is `<openxml/protocol/Protocol.hpp>`.

Pass the catalog's `wire_name` separately from one argument object. `validate` decodes the IDL fields and calls `openxml_cmd_validate`. Use it to check constraints such as matrix dimensions that JSON Schema cannot express. `execute` uses the same C write and read entry points as typed callers. The caller owns returned C handles. `execute_encoded` releases those handles and returns the C status plus a response in the input encoding.

```cpp
using namespace openxml::protocol;
std::string reply;
int code = execute_encoded(nullptr, view, "word.styles.inspect", Encoding::Json,
                           R"({"target_locator":"run:0","include_chain":false})", reply);
```

- The envelope contains `status` (`ok` or `failed`), `code`, `result` and `errors`. Absent values use null. An incremental write can return a receipt for the committed prefix alongside an error. A decoding error points to `/args` and leaves the document unchanged.
- JSON, definite-length CBOR and MessagePack accept unique UTF-8 text keys, finite numbers and at most 16 MiB, 128 nesting levels and 1,048,576 values per input. Unknown typed fields, tags, extensions and trailing data are rejected. Byte fields accept canonical padded base64 or native binary strings. `transcode` renders binary strings as base64 in JSON and treats untyped JSON strings as text.
- The IDL specifies wire field names, one-based indices, unit conversions and lowercase enums. The Agent catalog includes all operations and their runtime availability. The MCP catalog includes only exposed, available tools. Filter either by exact wire or legacy name, or by a prefix ending in `*`. Legacy names are discovery keys. Execute using the returned `name`.

### Representative operations and exact sizes

| Operation Key | `op_id` | Payload Class | Struct Sizes (Identical Across Five Target Layouts) |
| :--- | :--- | :--- | :--- |
| `word.table.insert_columns` | `0x01030004` | Class A (`A_FLAT_COMMAND`) | `openxml_cmd_word_insert_columns_t` = **88B** |
| `word.math.insert_omml` | `0x01050009` | Class B (`B_FLAT_NODE_POOL`) | `openxml_omml_node_t` = **32B**, `openxml_omml_props_t` = **32B**, `openxml_omml_tree_t` = **72B**, `openxml_cmd_word_insert_omml_t` = **48B** |
| `sheet.cells.write_matrix` | `0x02010002` | `FAST_PATH_MATRIX` | `openxml_cell_value_t` = **32B**, `openxml_sheet_matrix_write_req_t` = **72B**, `openxml_matrix_write_receipt_t` = **48B** |
| `word.styles.inspect` | `0x01010001` | Class C (`C_ARENA_RESULT`) | `openxml_resolved_run_style_t` = **88B** + opaque `openxml_result_t*` |

The four handlers share these entry points.
- `openxml_cmd_exec(doc, tx_or_null, op_id, req, out_receipt, out_err)`
- `openxml_view_exec(view, op_id, req, out_result, out_err)`
- `openxml_view_inspect_word_style(view, req, out_result, out_err)` / `openxml_result_as_word_style(res)` / `openxml_result_release(res)`

---

## 3. Class B Flat Node-Pool Example (Quadratic Formula $x = \frac{-b \pm \sqrt{b^2 - 4ac}}{2a}$)

- **`utf8_pool` (14 contiguous UTF-8 bytes)**: `"x=-b±b2-4ac2a"` (`±` takes 2 bytes; segment lengths sum `2 + 4 + 1 + 1 + 4 + 2 = 14`).
- **`nodes[]` (10 × 32B = 320 contiguous bytes, strictly preorder `parent_idx < idx`)**: root at `0`, `x=` at `1`, `FRAC` at `2`, `-b±` at `3`, `RAD` at `4`, `SUP` at `5`, `b` at `6`, `2` at `7`, `-4ac` at `8`, `2a` at `9`.

---

## 4. Wasm32 `Memory.grow` Safety Pattern

1. The Word SDK uses the module's `malloc` for one aligned scratch region per call. Copy any input that aliases linear memory before allocating.
2. **Recreate views from `memory.buffer` after each call into Wasm.** Keep numeric offsets across calls, including the call that returns a receipt or blob.
3. For Office Math, pack the UTF-8 pool, nodes, properties, tree and command using the offsets generated from `abi_layout_wasm32.json`. Leave padding zero and call `openxml_cmd_exec(...)` once.
4. Copy blob bytes before calling `openxml_blob_release`. Use `finally` to release leases and `free` the scratch region on both success and error.

See `spec/openxml_v4.idl.yaml` for the complete YAML schema.
