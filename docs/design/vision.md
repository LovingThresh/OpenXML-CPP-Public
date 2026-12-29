# OpenXML-CPP Vision

**[English](vision.md) | [简体中文](vision.zh-CN.md)**

## Mission

OpenXML-CPP is a native, headless OOXML document engine for C++ applications,
servers, desktop tools, and AI-assisted document workflows. It provides the
package and schema power needed to create, inspect, validate, edit, and save
Office documents without starting Microsoft Office.

The project is not measured by copying every shape of the .NET Open XML SDK.
Compatibility with OOXML and familiar SDK concepts is valuable, but C++ API
quality, safe ownership, bounded resource use, predictable errors, and external
consumability take priority over mechanical API parity.

## Users

- Native applications that create or modify DOCX, XLSX, and PPTX files.
- Server-side and batch systems that cannot depend on an Office process.
- Developer tools such as OpenXML-Workbench.
- Higher-level document systems such as DocGraph that consume OpenXML-CPP
  through an adapter.
- Language bindings that require a small, stable C ABI.

## Product shape

OpenXML-CPP serves three paths over one engine:

1. The full typed SDK for complete OPC and OOXML control.
2. Fluent APIs for common authoring and editing tasks.
3. A versioned C ABI for FFI and non-C++ consumers.

Host adapters remain thin. Office, Qt, MCP, workflow engines, translation,
Diff, and user interaction belong above the SDK boundary.

## Design principles

### Fidelity before convenience

Unknown content, extension namespaces, relationships, and unchanged package
bytes must survive round trips whenever possible. Convenience APIs may not
silently discard information they do not understand.

### Explicit resource contracts

Large or untrusted documents require byte, depth, event, and cancellation
limits. Streaming APIs state where their implementation is truly incremental
and where a backend still retains a tree.

### Safe package mutation

Part graph operations preserve relationship integrity, reject conflicts before
mutation, and expose commit or I/O failures. Destructors do not carry hidden
commit semantics.

### Small intentional public surfaces

Generated DOM APIs follow schema structure. Fluent APIs cover broad common
workflows and retain escape hatches instead of accumulating equivalent
overloads. Application-specific operations stay outside the SDK.

### Verifiable behavior

Contracts are backed by unit, integration, C ABI, and external-consumer tests.
Documentation describes validated behavior rather than future plans.

## Distribution

Today the repository carries two builds side by side:
- **Single-boundary release surface**: `OpenXML::C` (C ABI `0x00040000`, `126` exports), header-only C++23 `OpenXML::Fluent`, optional `OpenXML::Protocol` (JSON/CBOR/MessagePack), and native Python / Rust / TypeScript-Wasm bindings.
- **Single-boundary v4.0 kernel (`OPENXML_SINGLE_BOUNDARY=ON`)**: consolidates private L0/L1 code behind `OpenXML::C` v4 (`201/201` IDL ops, `126` pure-C exports) with optional `OpenXML::Protocol` (JSON / CBOR / MessagePack). Remaining v4.0 work adds Header-Only C++23 `OpenXML::Fluent`, Tier-1 native bindings, `OpenXML Live` host bridges, and cross-arch CI across desktop, server, Arm64/LoongArch64, mobile, WebAssembly, and WASI targets.

See [architecture.md](architecture.md) for the v4.x topology and boundaries,
[architecture-decisions.md](architecture-decisions.md) for `ADR-001`–`ADR-012`,
[sdk-contracts.md](sdk-contracts.md) for current contracts,
and [sdk-contracts.md](sdk-contracts.md) for the foundational runtime contracts.
