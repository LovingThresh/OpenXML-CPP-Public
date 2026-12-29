# OpenXML-CPP Architecture Boundaries and Naming

**[English](api-layers-and-naming.md) | [简体中文](api-layers-and-naming.zh-CN.md)**

OpenXML-CPP uses a **single isolated C ABI boundary** generated from [`spec/openxml_v4.idl.yaml`](../../spec/openxml_v4.idl.yaml). Callers identify each component's stability contract directly from its directory, symbol prefix, and CMake target.

## 1. Component Overview

| Component | CMake Target | Include Directory | Prefix / Namespace | Role & Boundary |
| --- | --- | --- | --- | --- |
| **Private Core** | *(internal object graph)* | `engine/l0_opc/include/`, `engine/l1_domain/include/`, `src/private/` | `ox::*`, `openxml::internal::*` | Strictly private OPC, ZIP, XML, validation, and domain logic. Compiled with `-fno-exceptions -fno-rtti` (`/EHs-c- /GR-`). Never exported or installed. |
| **Core C ABI** | `OpenXML::C` | `include/openxml/c/` | `openxml_*` | Sole binary boundary (pure C11, `126` exports, `201` IDL ops). Strictly zero JSON and zero third-party types. |
| **C++23 Fluent API** | `OpenXML::Fluent` | `include/openxml/fluent/` | `openxml::fluent::*` | Header-only RAII wrappers over `OpenXML::C`. Supports both exception-enabled and `-fno-exceptions` consumers. |
| **Protocol Adapter** (optional) | `OpenXML::Protocol` / `OpenXML::ProtocolC` | `protocol/l3_codec/` | `openxml::protocol::*` | Optional JSON / CBOR / MessagePack codec built separately on top of `OpenXML::C`. |
| **Language Bindings** | `bindings/{python,rust,ts_wasm}/` | Native wrappers | `openxml` / `@openxml/wasm` | Thin bindings over `OpenXML::C` with optional protocol integration. |

## 2. Physical Isolation and Automated Gates

1. **Boundary Audit** ([`tools/audit_boundary.py`](../../tools/audit_boundary.py)):
   - Verifies include isolation across private core, public C headers, Fluent wrappers, and protocol codec.
   - Verifies kernel compile flags (`/GR- /EHs-c-` or `-fno-exceptions -fno-rtti -fvisibility=hidden`).
   - Verifies the linked shared library exports exactly the declared pure-C symbol set (`engine/c_api/generated/exports.def`) with zero protocol symbol leakage.
2. **IDL Zero-Drift Gate** (`python tools/idl_compiler.py --check`):
   - Keeps C headers, dispatch/validation tables, cross-architecture ABI layout JSONs, and binding stubs strictly synchronized with `spec/openxml_v4.idl.yaml`.
3. **Standalone Pure-C Headers**:
   - Headers under `include/openxml/c/*.h` compile cleanly under strict C11 (`/TC /W4 /WX` on MSVC, `-Wall -Wpadded -Werror` on GCC/Clang).

## 3. Naming Conventions

- Name source and test files after the domain object and responsibility (e.g., `StreamCursor.cpp`, `WordTables.cpp`). Do not encode internal task or milestone identifiers in filenames, test names, or `@brief` comments.
- Keep `@file` identical to the exact filename basename.
- Use `snake_case` with domain prefixes (`openxml_word_*`, `openxml_sheet_*`, `openxml_deck_*`) for C ABI symbols and `PascalCase` / `snake_case` idiomatically inside language bindings.

See [`../design/architecture.md`](../design/architecture.md) and [`../design/c-abi-idl-spec.md`](../design/c-abi-idl-spec.md) for full specifications.
