# 更新日志 / Changelog

本项目遵循 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.0.0/) 与 [语义化版本](https://semver.org/lang/zh-CN/)。

---

## [0.4.2] - 2026-12-28

首个面向公开发布的单边界引擎基线，全栈版本号（C++ / CMake / vcpkg / Python / Rust / TypeScript-Wasm）统一为 `0.4.2`（C ABI `0x00040000`、`126` 个纯 C 导出、`201` 项强类型 IDL 操作）。

### 新增与改进
- **单一隔离 C ABI 边界**：内核编译于 `-fno-exceptions -fno-rtti`（`/EHs-c- /GR-`）隔离边界内，隐藏全部 C++ 符号，仅暴露纯 C11 接口 `OpenXML::C`；可选 JSON / CBOR / MessagePack 编解码器独立构建为 `OpenXML::Protocol` / `OpenXML::ProtocolC`。
- **完整三域文档支持**：覆盖 Word（`.docx`）、Excel（`.xlsx`）与 PowerPoint（`.pptx`）的创建、编辑、校验、批注/修订、OMML 数学公式、透视表、图表、SmartArt、媒体与流式读写。
- **多语言原生绑定**：
  - Header-Only C++23 `OpenXML::Fluent` 四层封装（`Result<T>`、粘性错误 `batch()`、可选 `throwing`、全量 `201` 项强类型 `exec()`，含 `132` 项命名领域操作）及 18 步渐进式独立样例（`samples/01`–`18`）
  - 零依赖 Python 3.10+ 绑定（`bindings/python/`）与随包 `openxml-office` 技能
  - 零运行时依赖 Rust SDK（`bindings/rust/`，`openxml-sys` + RAII `openxml`）
  - 单线程 Wasm32 / WASI Reactor SDK（`bindings/ts_wasm/`，支持 Word/Sheet/Deck）
- **安全与并发加固**：
  - 对压缩包大小、单条解压大小、累计解压总量、解压比、条目总数与 XML 嵌套深度启用显式预算；默认拒绝 DTD/XXE
  - `ReadView` 不可变快照与并发读线程隔离、`LiveSession` 并发序列化与原子分阶段发布
  - 并发冷读解压去重、关系与协议操作索引化查找、流式 ZIP 分页读取
- **开源合规与社区文档**：
  - 补齐官方 GNU AGPL-3.0 完整正文（`LICENSE-AGPL-3.0`）、根目录 `THIRD_PARTY_NOTICES.md` 及 `data/` 上游 `dotnet/Open-XML-SDK`（`.NET Foundation and Contributors`）MIT 归属说明
  - 新增结构化 GitHub Issue Forms、PR 模板、`SECURITY.md`、`CODE_OF_CONDUCT.md`、`COMMERCIAL.md`、`CLA.md` 与双语 `CONTRIBUTING` 指南

### 清理
- 移除所有已废弃的旧四层兼容代码、旧测试/示例与内部过程文档；统一构建、门禁（`tools/check_policy.py`）与跨平台 CI。
