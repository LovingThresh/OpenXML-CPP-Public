# OpenXML-CPP 愿景

**[English](vision.md) | [简体中文](vision.zh-CN.md)**

## 使命

OpenXML-CPP 是面向 C++ 应用、服务器、桌面工具和 AI 文档工作流的原生 headless
OOXML 文档引擎。它无需启动 Microsoft Office，即可创建、检查、校验、编辑和保存
Office 文档。

项目目标不是机械复制 .NET Open XML SDK 的每一种 API 形状。OOXML 兼容性与熟悉
概念仍然重要，但 C++ API 质量、安全所有权、有界资源、可预测错误和外部可消费性
优先级更高。

## 使用者

- 创建或修改 DOCX、XLSX 与 PPTX 的原生应用。
- 不能依赖 Office 进程的服务端与批处理系统。
- OpenXML-Workbench 等开发工具。
- 通过 adapter 消费 SDK 的 DocGraph 等上层文档系统。
- 需要小型稳定 C ABI 的语言绑定。

## 产品形态

同一个引擎提供三条路径：

1. 完整 typed SDK，提供 OPC 与 OOXML 控制。
2. Fluent API，覆盖常见创作与编辑任务。
3. 版本化 C ABI，服务 FFI 与非 C++ 消费方。

Host adapter 保持轻薄。Office、Qt、MCP、工作流、翻译、Diff 与用户交互属于 SDK
上层。

## 设计原则

### 高保真优先

未知内容、扩展命名空间、relationships 与未修改包字节应尽可能通过 round-trip。

### 明确资源契约

大文档或不可信文档必须支持 byte、depth、event 与 cancellation 限制。

### 安全包修改

Part 图操作维护 relationship 完整性，在修改前拒绝冲突，并显式报告 commit 或 I/O
失败。析构函数不承担隐藏提交。

### 小而明确的公共表面

generated DOM 保持 schema 形状；Fluent 覆盖广泛常见工作流并保留 escape hatch；
应用专属操作留在 SDK 外。

### 可验证行为

契约由 unit、integration、C ABI 与 external-consumer tests 支撑。文档描述已验证
行为，不把未来计划写成现状。

## 分发

当前仓库并行提供两种构建形态：
- **单边界发行面**：`OpenXML::C`（C ABI `0x00040000`，`126` 个导出）、纯头文件 C++23 `OpenXML::Fluent`、可选 `OpenXML::Protocol`（JSON / CBOR / MessagePack），以及 Python / Rust / TypeScript-Wasm 原生绑定。
- **`v4.0` 单边界内核（`OPENXML_SINGLE_BOUNDARY=ON`）**：私有 L0/L1 聚合在单一 `OpenXML::C` v4 边界之后（`201/201` 项 IDL 操作、`126` 个纯 C 导出），配合可选 `OpenXML::Protocol`（JSON / CBOR / MessagePack）。后续继续交付 Header-Only C++23 `OpenXML::Fluent`、Tier-1 多语言绑定、`OpenXML Live` 宿主桥与跨架构 CI（覆盖桌面、服务端、信创 Arm64/LoongArch64、移动端、WebAssembly 与 WASI）。

详见 [architecture.zh-CN.md](architecture.zh-CN.md)、[architecture-decisions.zh-CN.md](architecture-decisions.zh-CN.md)（`ADR-001` ~ `ADR-012`）与 [sdk-contracts.zh-CN.md](sdk-contracts.zh-CN.md)。
