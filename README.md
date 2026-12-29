# OpenXML-CPP

> **Modern C++23 OpenXML document engine** — headless, single-boundary C ABI, C++23 Fluent API, and native bindings for Python, Rust, and TypeScript/WebAssembly.

[![PyPI](https://img.shields.io/pypi/v/openxml-cpp.svg?color=7c3aed)](https://pypi.org/project/openxml-cpp/)
[![CI](https://github.com/LovingThresh/OpenXML-CPP-Public/actions/workflows/single-boundary.yml/badge.svg)](https://github.com/LovingThresh/OpenXML-CPP-Public/actions/workflows/single-boundary.yml)
[![Live Showcase](https://img.shields.io/badge/Live%20Showcase-openxml--x.cloud.run-0d9488.svg)](https://openxml-x.cloud.run)
[![C++23](https://img.shields.io/badge/C%2B%2B-23-blue.svg)](https://en.cppreference.com/w/cpp/23)
[![License: AGPL-3.0 / Commercial](https://img.shields.io/badge/License-AGPL--3.0%20%2F%20Commercial-blue.svg)](LICENSE)
[![CMake](https://img.shields.io/badge/CMake-3.25%2B-064F8C.svg)](https://cmake.org/)

**[English](README.md) | [简体中文](README.zh-CN.md) | [Interactive Showcase & Agent Install](https://openxml-x.cloud.run)**

---

## Try in 30 Seconds (Python + AI Agent Skill)

Prebuilt native wheels bundle the C++23 engine with zero runtime dependencies (`win_amd64` static CRT and `manylinux_2_28_x86_64`, Python 3.10+):

```bash
pip install openxml-cpp
python -m openxml.check
openxml-skill install --scope user --yes
```

> The PyPI distribution name is `openxml-cpp`; the Python import package remains `openxml`.
> Prefer one-click setup with Claude Code, Codex, Cursor, or Antigravity? Copy the agent install prompt on **[openxml-x.cloud.run](https://openxml-x.cloud.run)**.

## Overview

OpenXML-CPP is a headless C++23 engine for creating, reading, editing, and validating Microsoft Office documents without Microsoft Office, .NET, or a JVM:

- **Word** (`.docx`) — paragraphs, tables, styles, headers/footers, notes, content controls, templates, comments, tracked revisions, Office Math (OMML), and streaming story reading
- **Excel** (`.xlsx`) — worksheets, sparse/dense matrix writes, formulas, tables, pivot tables, charts, styles, protection, and streaming row reading/writing
- **PowerPoint** (`.pptx`) — slides, masters, layouts, themes, shapes, text, tables, charts, SmartArt, media, animations, comments, and streaming slide reading

### Core Engineering Guarantees

- **Atomic transactions & savepoints** — RAII rollback on error and nested `savepoint()` / `rollback_to()` recovery
- **MVCC immutable snapshots** — pinned `ReadView` reads with thread isolation and `changes_since()` inspection
- **Differential ECMA-376 validation** — compare `historical`, `current`, and `introduced` issues via `no_regressions()`
- **Explicit memory budgets & security limits** — bounded archive, decompression, entry-count, and nesting limits; DTD/XXE rejected by default
- **Isolated core C ABI** — engine compiled with `-fno-exceptions -fno-rtti` (`/EHs-c- /GR-`) behind a zero-JSON pure C11 boundary (`OpenXML::C`)

## Minimal Example

### C++23 Fluent (`Result<T>` + `transact()` + `batch()`)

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
            .add_heading(1, "Quarterly Summary")
            .add_paragraph("Generated natively without Microsoft Office.")
            .add_table({{"Quarter", "Revenue"}, {"Q1", "120"}})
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
    doc.add_heading("Quarterly Summary", 1)
    doc.add_paragraph("Generated natively without Microsoft Office.")
    result = doc.save_and_validate()
    assert result.ok
```

Explore the **18-step progressive C++23 & C11 learning path** in [`samples/`](samples/README.md) (`01`–`18`), the [Fluent four-layer design notes](include/openxml/fluent/README.md), and the binding READMEs below.

## Architecture

OpenXML-CPP exposes a single isolated ABI boundary generated from [`spec/openxml_v4.idl.yaml`](spec/openxml_v4.idl.yaml):

| Component | Target / Package | Description |
| --- | --- | --- |
| **Core C ABI** | `OpenXML::C` | Stable pure-C interface (`126` exports, `201` IDL operations), zero JSON inside the engine |
| **C++23 Fluent API** | `OpenXML::Fluent` | Header-only four-layer C++23 wrappers ([design notes](include/openxml/fluent/README.md)): `Result<T>`, sticky-error `batch()`, optional `throwing`, and type-checked `exec()` across all `201` operations (`132` named) |
| **Protocol Adapter** (optional) | `OpenXML::Protocol` / `OpenXML::ProtocolC` | Optional JSON / CBOR / MessagePack codec built separately from the core library |
| **Python Binding** | [`bindings/python/`](bindings/python/README.md) | Zero-dependency Python 3.10+ `ctypes` package over `OpenXML::C` (`pip install openxml-cpp`, `import openxml`) + bundled `openxml-office` AI agent skill |
| **Rust SDK** | [`bindings/rust/`](bindings/rust/README.md) | `openxml-sys` + safe RAII `openxml` Cargo workspace |
| **TypeScript / Wasm** | [`bindings/ts_wasm/`](bindings/ts_wasm/README.md) | Single-threaded Wasm32 / WASI reactor SDK |

See [docs/README.md](docs/README.md) for architecture, design specifications, and runtime contracts.

## Quick Start

### Prerequisites

- **Compiler (C++23)**: GCC 14+, Clang 18+, MSVC 19.40+, or Apple Clang 15+
- **CMake** 3.25+ and **Ninja**
- **vcpkg** (`pugixml`, `expat`, `zlib`)
- **Python 3.10+** with `PyYAML` (for schema and IDL code generation)

### 1. Generate Schema Sources

The schema snapshot lives in [`data/`](data/README.md). Generate build inputs locally before configuring CMake:

```bash
cd tools
python -m codegen --data-dir ../data --output-dir ../generated
cd ..
```

### 2. Build and Test

Set `VCPKG_ROOT` to your local vcpkg installation first (used by `CMakePresets.json`: e.g. `export VCPKG_ROOT=/path/to/vcpkg` on Linux/macOS or `$env:VCPKG_ROOT = "C:\path\to\vcpkg"` in PowerShell):

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

For cross-compilation (WebAssembly / Arm64 / LoongArch64), see [tools/README.md](tools/README.md). For the 18 standalone installed-SDK C/C++ samples (`01`–`18`), see [`samples/`](samples/README.md).

## Consuming via CMake

```cmake
find_package(OpenXML CONFIG REQUIRED)

# Pure C ABI
target_link_libraries(my_c_app PRIVATE OpenXML::C)

# Header-only C++23 Fluent wrappers
target_link_libraries(my_cpp_app PRIVATE OpenXML::Fluent)

# Optional protocol adapter (when built with -DOPENXML_BUILD_PROTOCOL=ON)
target_link_libraries(my_proto_app PRIVATE OpenXML::Protocol)
```

## Contributing

Contributions are welcome! Please read [CONTRIBUTING.md](CONTRIBUTING.md) ([简体中文](CONTRIBUTING.zh-CN.md)), our [CLA](CLA.md), [Code of Conduct](CODE_OF_CONDUCT.md), and [SECURITY.md](SECURITY.md) (for private vulnerability reporting) before opening an issue or pull request.

## License

Dual-licensed under **GNU AGPL v3.0 (or later)** or a **Commercial License**. See:

- [LICENSE](LICENSE) — dual-license summary and commercial licensing notice
- [LICENSE-AGPL-3.0](LICENSE-AGPL-3.0) — full text of the GNU Affero General Public License v3.0
- [COMMERCIAL.md](COMMERCIAL.md) — AGPL-3.0 vs Commercial License comparison and evaluation process
- [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) — third-party dependency licenses (`pugixml`, `Expat`, `zlib`, `dotnet/Open-XML-SDK` schema metadata, and `fast_float` for WebAssembly)

Distribution and remote network interaction with modified versions may trigger corresponding source-code obligations under GNU AGPL v3.0 (see Section 13 of [LICENSE-AGPL-3.0](LICENSE-AGPL-3.0)). Please consult the complete license text for applicable conditions. A separate Commercial License is available for users requiring alternative terms; contact `liuyegugugaga@gmail.com`.

## Independence and Trademarks

OpenXML-CPP is an independent implementation for working with Office Open XML files (ECMA-376 / ISO/IEC 29500). It is not affiliated with, endorsed by, or sponsored by Microsoft, and is not an official distribution or binding of the Microsoft Open XML SDK.

Microsoft, Microsoft Office, Word, Excel, and PowerPoint are trademarks of the Microsoft group of companies. All other trademarks belong to their respective owners.
