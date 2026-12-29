# 贡献指南

**[English](CONTRIBUTING.md) | [简体中文](CONTRIBUTING.zh-CN.md)**

感谢你参与 OpenXML-CPP！无论是反馈真实 Office 文档的兼容性问题、完善文档，还是优化 C++23 内核，我们都非常欢迎。

## 30 秒代码导览

| 你想修改的内容 | 目录 / 文件 | 对应检查与测试 |
| --- | --- | --- |
| ZIP / OPC / 流式 XML / 安全配额 | `engine/l0_opc/` | `kernel_tests` |
| Word（`.docx`）领域逻辑 | `engine/l1_domain/word/` | `abi_word_*`、`conformance_word_*` |
| Excel（`.xlsx`）领域逻辑 | `engine/l1_domain/sheet/` | `abi_sheet_*`、`conformance_sheet_*` |
| PowerPoint（`.pptx`）领域逻辑 | `engine/l1_domain/deck/` | `abi_deck_*`、`conformance_deck_*` |
| 纯 C ABI 与 IDL 操作定义 | `spec/openxml_v4.idl.yaml` → `tools/idl_compiler.py` | `abi_layout`、`audit_boundary.py` |
| 可选 JSON/CBOR/MsgPack 协议层 | `protocol/l3_codec/` | `conformance_vectors`、`tests/abi/Protocol.cpp` |
| 纯头文件 C++23 Fluent 封装 | `include/openxml/fluent/` | `abi_fluent`、`abi_fluent_noexcept` |
| Python / Rust / TS-Wasm 绑定 | `bindings/python/`、`bindings/rust/`、`bindings/ts_wasm/` | 对应语言的测试套件 |
| Schema 代码生成 | `tools/codegen/` 与 `data/` | `codegen_tests` |

## 环境准备

克隆仓库后建议启用本地 Git Hooks：

```bash
git config core.hooksPath .githooks
```

构建前先在本地生成 Schema 源码：

```bash
cd tools
python -m codegen --data-dir ../data --output-dir ../generated
cd ..
```

## 构建与测试

使用 CMake Preset 配置、构建与测试：

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

WebAssembly / Arm64 / LoongArch64 交叉编译见 [tools/README.md](tools/README.md)；构建问题排查见 [docs/troubleshooting.zh-CN.md](docs/troubleshooting.zh-CN.md)。

## 提交高质量 Bug 报告与 PR

- **缺陷与文档兼容性**：请使用 `.github/ISSUE_TEMPLATE/` 下的结构化表单提交；若附带样本文件，请务必先脱敏（不含涉密信息、个人数据或商业字体）。
- **回归测试**：修复 Bug 时请尽量在 `tests/abi/`、`tests/kernel/`、`tests/conformance/` 或对应语言绑定测试目录补充最小复现测试。
- **安全漏洞**：切勿提交公开 Issue，请遵循 [SECURITY.md](SECURITY.md) 的私密上报流程。

## 提交前必跑检查

提交或发起 Pull Request 前，请运行静态门禁：

```bash
python tools/check_policy.py
```

若修改了公开头文件、ABI 导出或 `spec/openxml_v4.idl.yaml`，请同时针对构建目录运行边界审计：

```bash
python -B tools/audit_boundary.py --build build-release --library build-release/engine/openxml.dll
```

（Linux/macOS 上传入 `build-release/engine/libopenxml.so` 或 `.dylib`。）

## 仓库核心规范

- **禁止手改 `generated/` 源码**：请修改 `tools/codegen/*.py` 或 `spec/openxml_v4.idl.yaml` 后重新生成。
- **`engine/` 内核禁止异常与 RTTI**：核心在 `-fno-exceptions -fno-rtti`（`/EHs-c- /GR-`）下编译，统一使用显式错误返回。
- **`engine/` 内核禁止直接使用 `std::thread`**：请改用 `ParallelWorkers`。
- **`OpenXML::C` 禁止泄漏第三方类型或协议依赖**：JSON/CBOR/MessagePack 编解码器严格隔离在 `protocol/l3_codec/`。
- **提交信息遵循 Conventional Commits**：小写标题、`<= 72` 字符、无末尾句号（例如 `fix(sheet): preserve cached values on unsupported formulas`）。

## 社区规范与双许可贡献声明

- 参与社区交流须遵守[行为准则](CODE_OF_CONDUCT.md)。
- 提交 Pull Request 即表示你同意[贡献者许可协议（CLA）](CLA.md)，确认拥有该贡献的合法授权，并同意其按本项目双许可协议（[LICENSE](LICENSE) 与 [LICENSE-AGPL-3.0](LICENSE-AGPL-3.0)）分发；建议提交时附带 `Signed-off-by:`（`git commit -s`）声明代码来源。
