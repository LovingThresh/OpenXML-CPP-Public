# OpenXML-CPP 架构边界与命名规范

**[English](api-layers-and-naming.md) | [简体中文](api-layers-and-naming.zh-CN.md)**

OpenXML-CPP 采用由 [`spec/openxml_v4.idl.yaml`](../../spec/openxml_v4.idl.yaml) 单向生成的**单一隔离 C ABI 边界**。开发者可直接通过目录、符号前缀与 CMake 目标判断各组件的稳定性契约。

## 1. 组件总览

| 组件 | CMake 目标 | 头文件目录 | 符号前缀 / 命名空间 | 职责与边界 |
| --- | --- | --- | --- | --- |
| **私有内核** | *（内部对象图）* | `engine/l0_opc/include/`、`engine/l1_domain/include/`、`src/private/` | `ox::*`、`openxml::internal::*` | 严格私有的 OPC、ZIP、XML、校验与领域逻辑。在 `-fno-exceptions -fno-rtti`（`/EHs-c- /GR-`）下编译，不导出也不安装。 |
| **核心 C ABI** | `OpenXML::C` | `include/openxml/c/` | `openxml_*` | 唯一二进制边界（纯 C11，`126` 个导出、`201` 项 IDL 操作），零 JSON 与零第三方类型泄漏。 |
| **C++23 Fluent API** | `OpenXML::Fluent` | `include/openxml/fluent/` | `openxml::fluent::*` | 基于 `OpenXML::C` 的纯头文件 RAII 封装，同时支持异常与无异常消费方。 |
| **协议适配层**（可选） | `OpenXML::Protocol` / `OpenXML::ProtocolC` | `protocol/l3_codec/` | `openxml::protocol::*` | 独立构建的可选 JSON / CBOR / MessagePack 编解码器，仅依赖公开 `OpenXML::C`。 |
| **语言绑定** | `bindings/{python,rust,ts_wasm}/` | 原生绑定包 | `openxml` / `@openxml/wasm` | 基于 `OpenXML::C` 的薄封装，按需接入可选协议层。 |

## 2. 物理隔离与自动化门禁

1. **边界审计**（[`tools/audit_boundary.py`](../../tools/audit_boundary.py)）：
   - 校验私有内核、公开 C 头文件、Fluent 封装与协议层之间的单向引用边界；
   - 校验内核编译选项（`/GR- /EHs-c-` 或 `-fno-exceptions -fno-rtti -fvisibility=hidden`）；
   - 校验最终动态库导出表与 `engine/c_api/generated/exports.def` 完全一致，且零协议符号泄漏。
2. **IDL 零漂移门禁**（`python tools/idl_compiler.py --check`）：
   - 保证 C 头文件、校验/分发表、跨架构 ABI 布局文件与绑定桩代码严格同步于 `spec/openxml_v4.idl.yaml`。
3. **纯 C 头文件独立编译**：
   - `include/openxml/c/*.h` 必须在严格 C11 模式下无警告通过编译（MSVC `/TC /W4 /WX`、GCC/Clang `-Wall -Wpadded -Werror`）。

## 3. 命名约定

- 源码与测试文件以领域对象和职责命名（如 `StreamCursor.cpp`、`WordTables.cpp`），不得在文件名、测试名或 `@brief` 中编码内部任务或里程碑编号。
- `@file` 必须与实际文件名完全一致。
- C ABI 使用带域前缀的 `snake_case`（如 `openxml_word_*`、`openxml_sheet_*`、`openxml_deck_*`），各语言绑定遵循各自生态惯例。

完整规范详见 [`../design/architecture.zh-CN.md`](../design/architecture.zh-CN.md) 与 [`../design/c-abi-idl-spec.zh-CN.md`](../design/c-abi-idl-spec.zh-CN.md)。
