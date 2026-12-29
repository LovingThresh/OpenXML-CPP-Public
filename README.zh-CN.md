# OpenXML-CPP

> **现代 C++23 OpenXML 文档引擎** — 无头运行、单一稳定 C ABI 边界、C++23 Fluent API，以及 Python / Rust / TypeScript-Wasm 原生绑定。

[![PyPI](https://img.shields.io/pypi/v/openxml-cpp.svg?color=7c3aed)](https://pypi.org/project/openxml-cpp/)
[![CI](https://github.com/LovingThresh/OpenXML-CPP-Public/actions/workflows/single-boundary.yml/badge.svg)](https://github.com/LovingThresh/OpenXML-CPP-Public/actions/workflows/single-boundary.yml)
[![Live Showcase](https://img.shields.io/badge/Live%20Showcase-openxml--x.cloud.run-0d9488.svg)](https://openxml-x.cloud.run)
[![C++23](https://img.shields.io/badge/C%2B%2B-23-blue.svg)](https://en.cppreference.com/w/cpp/23)
[![License: AGPL-3.0 / Commercial](https://img.shields.io/badge/License-AGPL--3.0%20%2F%20Commercial-blue.svg)](LICENSE)
[![CMake](https://img.shields.io/badge/CMake-3.25%2B-064F8C.svg)](https://cmake.org/)

**[English](README.md) | [简体中文](README.zh-CN.md) | [在线交互展示与 Agent 一键安装](https://openxml-x.cloud.run)**

---

## 30 秒上手（Python + AI Agent Skill）

预编译原生 Wheel 自带 C++23 内核且零运行依赖（覆盖 `win_amd64` 静态 CRT 与 `manylinux_2_28_x86_64`，Python 3.10+）：

```bash
pip install openxml-cpp
python -m openxml.check
openxml-skill install --scope user --yes
```

> PyPI 包名为 `openxml-cpp`，Python 导入名保持 `openxml`。
> 想让 Claude Code / Codex / Cursor / Antigravity 自动安装与自检？前往 **[openxml-x.cloud.run](https://openxml-x.cloud.run)** 一键复制安装提示词。

## 简介

OpenXML-CPP 是一个无头 C++23 文档引擎，无需安装 Microsoft Office、.NET 或 JVM 即可创建、读取、编辑和校验 Office 文档：

- **Word**（`.docx`）— 段落、表格、样式、页眉页脚、脚注尾注、内容控件、模板、批注、修订、公式（OMML）与流式故事读取
- **Excel**（`.xlsx`）— 工作表、稀疏/稠密矩阵写入、公式、表、透视表、图表、样式、保护与流式行读写
- **PowerPoint**（`.pptx`）— 幻灯片、母版、版式、主题、形状、文本、表格、图表、SmartArt、媒体、动画、批注与流式读取

### 核心工程特性

- **原子事务与 Savepoint 回滚** — 失败时 RAII 自动回滚，支持嵌套 `savepoint()` / `rollback_to()` 恢复
- **MVCC 不可变快照** — 固定版本 `ReadView` 并发读线程隔离，支持 `changes_since()` 变更追踪
- **差量 ECMA-376 校验** — 区分 `historical`、`current` 与 `introduced` 问题，通过 `no_regressions()` 守护回归
- **显式内存预算与安全防线** — 对压缩包大小、解压体积、条目数与 XML 嵌套深度施加显式预算；默认拒绝 DTD/XXE
- **无异常隔离 C ABI 内核** — 内核在 `-fno-exceptions -fno-rtti`（`/EHs-c- /GR-`）边界内编译，对外暴露零 JSON 的纯 C11 接口（`OpenXML::C`）

## 最小示例

### C++23 Fluent（`Result<T>` + `transact()` + `batch()`）

```cpp
#include <openxml/fluent.hpp>
#include <expected>
#include <filesystem>

auto build_report(const std::filesystem::path& path) -> openxml::fluent::Status {
    using namespace openxml::fluent;
    auto env = Env::create();
    if (!env) return std::unexpected(env.error());
    auto doc = env->create_word();
    if (!doc) return std::unexpected(doc.error());

    auto written = doc->transact([](Transaction& tx) -> Status {
        return tx.word().batch()
            .add_heading(1, "季度摘要")
            .add_paragraph("无需安装 Microsoft Office 即可原生生成。")
            .add_table({{"季度", "营收"}, {"Q1", "120"}})
            .finish();
    });
    if (!written) return written;

    auto report = doc->validate();
    if (!report) return std::unexpected(report.error());
    if (!report->no_regressions()) return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    return doc->save(path);
}
```

### Python

```python
import openxml

with openxml.Document.create("report.docx") as doc:
    doc.add_heading("季度摘要", 1)
    doc.add_paragraph("无需安装 Microsoft Office 即可原生生成。")
    result = doc.save_and_validate()
    assert result.ok
```

完整体验请查阅 **18 步渐进式 C++23 / C11 学习路径** [`samples/`](samples/README.md)（`01`–`18`）、[Fluent 四层架构设计备忘](include/openxml/fluent/README.md) 及下方各语言绑定文档。

## 架构总览

OpenXML-CPP 由单一 IDL 契约 [`spec/openxml_v4.idl.yaml`](spec/openxml_v4.idl.yaml) 生成唯一的隔离 ABI 边界：

| 组件 | 目标 / 包 | 说明 |
| --- | --- | --- |
| **Core C ABI** | `OpenXML::C` | 稳定的纯 C 接口（`126` 个导出、`201` 项 IDL 操作），内核零 JSON 依赖 |
| **C++23 Fluent API** | `OpenXML::Fluent` | 纯头文件四层 C++23 封装（[设计备忘](include/openxml/fluent/README.md)）：`Result<T>`、粘性错误 `batch()`、可选 `throwing` 与全量 `201` 项强类型 `exec()`（含 `132` 项命名操作） |
| **Protocol Adapter**（可选） | `OpenXML::Protocol` / `OpenXML::ProtocolC` | 独立构建的可选 JSON / CBOR / MessagePack 协议编解码器 |
| **Python 绑定** | [`bindings/python/`](bindings/python/README.md) | 零依赖 Python 3.10+ `ctypes` 绑定（`pip install openxml-cpp`，`import openxml`）+ 随包 `openxml-office` AI Agent Skill |
| **Rust SDK** | [`bindings/rust/`](bindings/rust/README.md) | `openxml-sys` + 安全 RAII `openxml` Cargo 工作区 |
| **TypeScript / Wasm** | [`bindings/ts_wasm/`](bindings/ts_wasm/README.md) | 单线程 Wasm32 / WASI reactor SDK |

架构设计、运行时契约与安装说明见 [docs/README.zh-CN.md](docs/README.zh-CN.md)。

## 快速开始

### 环境要求

- **C++23 编译器**：GCC 14+、Clang 18+、MSVC 19.40+ 或 Apple Clang 15+
- **CMake** 3.25+ 与 **Ninja**
- **vcpkg**（依赖：`pugixml`、`expat`、`zlib`）
- **Python 3.10+** 与 `PyYAML`（用于生成 Schema 与 IDL 产物）

### 1. 生成 Schema 源码

Schema 快照位于 [`data/`](data/README.md)。配置 CMake 前先在本地生成构建输入：

```bash
cd tools
python -m codegen --data-dir ../data --output-dir ../generated
cd ..
```

### 2. 构建与测试

运行 Preset 前请先设置本地 `VCPKG_ROOT` 环境变量（`CMakePresets.json` 依赖它定位工具链，例如 Linux/macOS 执行 `export VCPKG_ROOT=/path/to/vcpkg`，PowerShell 执行 `$env:VCPKG_ROOT = "C:\path\to\vcpkg"`）：

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

WebAssembly / Arm64 / LoongArch64 交叉编译见 [tools/README.md](tools/README.md)；18 个基于已安装 SDK 的独立 C/C++ 渐进式样例（`01`–`18`）见 [`samples/`](samples/README.md)。

## CMake 接入

```cmake
find_package(OpenXML CONFIG REQUIRED)

# 纯 C ABI
target_link_libraries(my_c_app PRIVATE OpenXML::C)

# 纯头文件 C++23 Fluent 封装
target_link_libraries(my_cpp_app PRIVATE OpenXML::Fluent)

# 可选协议适配层（需以 -DOPENXML_BUILD_PROTOCOL=ON 构建）
target_link_libraries(my_proto_app PRIVATE OpenXML::Protocol)
```

## 参与贡献

欢迎提交 Issue 与 Pull Request！提单或发起 PR 前请阅读[贡献指南](CONTRIBUTING.zh-CN.md)（[English](CONTRIBUTING.md)）、[贡献者许可协议](CLA.md)、[行为准则](CODE_OF_CONDUCT.md)及[安全策略](SECURITY.md)（安全漏洞请走私密通道）。

## 许可证

本项目采用 **GNU AGPL v3.0（或更高版本）/ 商业双许可**：

- [LICENSE](LICENSE) — 双许可摘要与商业授权说明
- [LICENSE-AGPL-3.0](LICENSE-AGPL-3.0) — GNU Affero General Public License v3.0 完整正文
- [COMMERCIAL.md](COMMERCIAL.md) — AGPL-3.0 与商业授权对比及评估流程
- [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) — 第三方依赖许可声明（`pugixml`、`Expat`、`zlib`、`dotnet/Open-XML-SDK` Schema 元数据、以及 Wasm 构建使用的 `fast_float`）

分发及通过网络与修改版本进行远程交互可能触发 GNU AGPL v3.0 的相应源码提供义务（详见 [LICENSE-AGPL-3.0](LICENSE-AGPL-3.0) 第 13 条），具体适用条件以完整协议正文为准。如需其他许可条款，可申请商业授权，联系邮箱：`liuyegugugaga@gmail.com`。

## 独立性与商标声明

OpenXML-CPP 是用于处理 Office Open XML 文件（ECMA-376 / ISO/IEC 29500）的独立实现，与 Microsoft 无关联、未获其背书或赞助，也不是 Microsoft Open XML SDK 的官方发行版或绑定。

Microsoft、Microsoft Office、Word、Excel 与 PowerPoint 是 Microsoft 集团公司的商标，其他商标归其各自所有者所有。
