# OpenXML-CPP C ABI v4 接口定义与二进制布局规范

**[English](c-abi-idl-spec.md) | [简体中文](c-abi-idl-spec.zh-CN.md)**

> 单边界构建使用仓库根目录下的 `spec/openxml_v4.idl.yaml`。
> **当前基线**：`OpenXML::C` C ABI `0x00040000`，由 `spec/openxml_v4.idl.yaml` 单向生成。

---

## 一、统一对齐与版本头（`openxml_abi.h`）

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
    uint32_t struct_size; /* 调用方 sizeof(*req) */
    uint16_t abi_minor;   /* 调用方编译期 OPENXML_ABI_MINOR */
    uint16_t flags;       /* v4.0 必须为 0；服务端遇未知非零位一律拒绝 */
} openxml_hdr_t; /* 8B */

typedef struct openxml_str_t {
    OPENXML_PTR_FIELD(const char*, ptr); /* off 0..7 */
    uint32_t byte_len;                   /* off 8..11 */
    uint32_t reserved;                   /* off 12..15，必须为 0 */
} openxml_str_t; /* 16B, align=8 */
```

由此保证 **x64（Win/SysV）、Arm64、LoongArch64、Wasm32** 四个目标的结构体 `sizeof`、`alignof` 与每一字段偏移完全一致且 `-Wpadded` 零告警。

---

## 二、操作目录和受检分发

编译器从 [v4 IDL](../../spec/openxml_v4.idl.yaml) 生成 **201** 组 C11 请求类型和强类型内联入口（包含 173 个存量操作和 28 个新增操作），`engine/c_api/generated/exports.def` 共导出 **114** 个纯 C 符号。运行 `python3 tools/idl_compiler.py --check` 可查生成产物是否同步。

1. 从 0 遍历至 `openxml_operation_count() - 1`。`openxml_operation_at(index)` 返回按 ID 排序的只读记录，指针在库卸载前有效，越界返回空指针。持久化时保存操作 ID，目录索引可能变化。
2. 请求清零后设置 `hdr.struct_size = sizeof(request)`，按头文件标注设置传入字段的存在位。位号 `n` 对应第 `n / 64` 个字的第 `n % 64` 位。可扩展结构通过指针或带步长的切片引用。按值嵌套会在 IDL 编译阶段报错。
3. `openxml_cmd_validate(id, &request, sizeof(request))` 可在打开文档前校验请求。字节数限定外层结构，调用方负责保证字符串、切片和嵌套指针在调用期间可读。定位目标和能否执行需在分发时确认。通用节点池按前序排列，根的父索引为 `UINT32_MAX`，只有对象的直接子项携带键。偏移和长度均以共享池中的 UTF-8 字节计。
4. 先检查 `available`，再调用强类型入口。写入走 `openxml_cmd_exec` 并返回回执。Class C 查询在固定视图上走 `openxml_view_exec`，使用后调用 `openxml_result_release`。禁用域返回 `OPENXML_ERR_FEATURE_DISABLED`。合法请求尚无处理函数时返回 `OPENXML_ERR_UNSUPPORTED_REQUIRED`，文档版本保持不变。

内核的 **201/201** 项操作（涵盖 Package、Word、Excel 与 PowerPoint）均已接入，并通过纯 C 与 `OpenXML::Protocol`（JSON / CBOR / MessagePack）一致性验证。

### 可选协议适配器

设置 `OPENXML_BUILD_PROTOCOL=ON` 可构建并安装 C++23 静态库 `OpenXML::Protocol`。它仅依赖 `OpenXML::C`，默认关闭。安装后包含 `<openxml/protocol/Protocol.hpp>` 即可使用。

将目录中的 `wire_name` 与单个参数对象分开传入。`validate` 按 IDL 解码后调用 `openxml_cmd_validate`，可检查矩阵行列数与元素数等 JSON Schema 无法表达的约束。`execute` 和强类型调用方共用 C 读写入口，由调用方释放返回的 C 句柄。`execute_encoded` 负责释放句柄，返回 C 状态码，并按请求编码写出回执。

```cpp
using namespace openxml::protocol;
std::string reply;
int code = execute_encoded(nullptr, view, "word.styles.inspect", Encoding::Json,
                           R"({"target_locator":"run:0","include_chain":false})", reply);
```

- 回执包含 `status`（`ok` 或 `failed`）、`code`、`result` 和 `errors`。缺失值用 null 表示。增量写入遇错时仍可返回已提交部分的回执。解码错误定位到 `/args`，文档保持不变。
- JSON、定长 CBOR 和 MessagePack 要求键为互不重复的 UTF-8 文本，数值有限。单次输入上限为 16 MiB、128 层和 1,048,576 个值。拒绝强类型对象中的未知字段、CBOR 标签、MessagePack 扩展和尾随数据。字节字段接受规范补位的 base64 或原生二进制串。`transcode` 转成 JSON 时将二进制串写为 base64，读入无类型信息的 JSON 字符串时保留文本。
- IDL 定义字段名、从 1 起算的下标、单位换算和小写枚举。Agent 目录列出所有操作及其运行时可用性。MCP 目录只列出允许公开且可执行的工具。两者均可按协议名、旧名或以 `*` 结尾的前缀筛选。旧名用于检索，执行时传入返回的 `name`。

### 四类典型操作的 C11 布局与静态偏移守卫

| 操作键 | `op_id` | 载荷类型 | 核心结构体字节数（4 架构一致） |
| :--- | :--- | :--- | :--- |
| `word.table.insert_columns` | `0x01030004` | Class A (`A_FLAT_COMMAND`) | `openxml_cmd_word_insert_columns_t` = **88B** |
| `word.math.insert_omml` | `0x01050009` | Class B (`B_FLAT_NODE_POOL`) | `openxml_omml_node_t` = **32B** · `openxml_omml_props_t` = **32B** · `openxml_omml_tree_t` = **72B** · `openxml_cmd_word_insert_omml_t` = **48B** |
| `sheet.cells.write_matrix` | `0x02010002` | `FAST_PATH_MATRIX` | `openxml_cell_value_t` = **32B** · `openxml_sheet_matrix_write_req_t` = **72B** · `openxml_matrix_write_receipt_t` = **48B** |
| `word.styles.inspect` | `0x01010001` | Class C (`C_ARENA_RESULT`) | `openxml_resolved_run_style_t` = **88B** + 不透明 `openxml_result_t*` |

下列入口共用同一套预检。
- `openxml_cmd_exec(doc, tx_or_null, op_id, req, out_receipt, out_err)`
- `openxml_view_exec(view, op_id, req, out_result, out_err)`
- `openxml_view_inspect_word_style(view, req, out_result, out_err)` / `openxml_result_as_word_style(res)` / `openxml_result_release(res)`

---

## 三、Class B 扁平节点池示例（二次公式 $x = \frac{-b \pm \sqrt{b^2 - 4ac}}{2a}$）

- **`utf8_pool`（14 字节连续内存）**：`"x=-b±b2-4ac2a"`（`±` UTF-8 占 2 字节，各段字节长之和 `2 + 4 + 1 + 1 + 4 + 2 = 14`）。
- **`nodes[]`（10 × 32B = 320 字节连续数组，严格满足拓扑前序 `parent_idx < idx`）**：

| `idx` | `kind` | `role` | `parent` | `first_child` | `next_sibling` | `text_off` | `text_len` | `props_idx` | 对应片段 |
| ---: | :--- | :--- | ---: | ---: | ---: | ---: | ---: | ---: | :--- |
| `0` | `ROOT` | `NONE` | `NONE` | `1` | `NONE` | `0` | `0` | `NONE` | 整式根 |
| `1` | `RUN` | `BODY` | `0` | `NONE` | `2` | `0` | `2` | `NONE` | `"x="` |
| `2` | `FRAC` | `BODY` | `0` | `3` | `NONE` | `0` | `0` | `0` | 分式 (`BAR`) |
| `3` | `RUN` | `NUM` | `2` | `NONE` | `4` | `2` | `4` | `NONE` | `"-b±"` |
| `4` | `RAD` | `NUM` | `2` | `5` | `9` | `0` | `0` | `1` | 根式 (`hide_deg=YES`) |
| `5` | `SUP` | `RAD_E` | `4` | `6` | `8` | `0` | `0` | `NONE` | 上标 $b^2$ |
| `6` | `RUN` | `BASE` | `5` | `NONE` | `7` | `6` | `1` | `NONE` | `"b"` |
| `7` | `RUN` | `SUP` | `5` | `NONE` | `NONE` | `7` | `1` | `NONE` | `"2"` |
| `8` | `RUN` | `RAD_E` | `4` | `NONE` | `NONE` | `8` | `4` | `NONE` | `"-4ac"` |
| `9` | `RUN` | `DEN` | `2` | `NONE` | `NONE` | `12` | `2` | `NONE` | `"2a"` |

## 四、Wasm32 `Memory.grow` 防护模式

1. Word SDK 每次调用用模块导出的 `malloc` 申请一块对齐的连续暂存区。如果输入来自同一块线性内存，先复制再分配。
2. **每次调用 Wasm 返回后都从 `memory.buffer` 重取视图**，跨调用只保留数值偏移，包括读取回执或 Blob 前的调用。
3. 插入 Office Math 时，按 `abi_layout_wasm32.json` 生成的偏移写入 UTF-8 字节池、节点、属性、树和命令，填充位清零，调用一次 `openxml_cmd_exec(...)`。
4. 在 `openxml_blob_release` 前复制 Blob 字节。用 `finally` 保证成功与出错时都释放租约并 `free` 暂存区。

完整字段级 YAML 定义见 `spec/openxml_v4.idl.yaml`。
