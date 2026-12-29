# Contributing to OpenXML-CPP

**[English](CONTRIBUTING.md) | [简体中文](CONTRIBUTING.zh-CN.md)**

Thank you for your interest in contributing to OpenXML-CPP! Whether you are reporting a tricky Office file compatibility issue, improving docs, or optimizing the C++23 kernel, we welcome your help.

## Quick Codebase Map (30 Seconds)

| What you want to work on | Where to look | Key check / test |
| --- | --- | --- |
| ZIP / OPC / streaming XML / budgets | `engine/l0_opc/` | `kernel_tests` |
| Word (`.docx`) domain logic | `engine/l1_domain/word/` | `abi_word_*`, `conformance_word_*` |
| Excel (`.xlsx`) domain logic | `engine/l1_domain/sheet/` | `abi_sheet_*`, `conformance_sheet_*` |
| PowerPoint (`.pptx`) domain logic | `engine/l1_domain/deck/` | `abi_deck_*`, `conformance_deck_*` |
| Public C ABI & IDL operations | `spec/openxml_v4.idl.yaml` → `tools/idl_compiler.py` | `abi_layout`, `audit_boundary.py` |
| Optional JSON/CBOR/MsgPack protocol | `protocol/l3_codec/` | `conformance_vectors`, `tests/abi/Protocol.cpp` |
| Header-only C++23 Fluent wrappers | `include/openxml/fluent/` | `abi_fluent`, `abi_fluent_noexcept` |
| Python / Rust / TS-Wasm bindings | `bindings/python/`, `bindings/rust/`, `bindings/ts_wasm/` | Binding-specific test suites |
| Schema code generation | `tools/codegen/` & `data/` | `codegen_tests` |

## Setup

Enable the repository Git hooks after cloning:

```bash
git config core.hooksPath .githooks
```

Generate the Schema sources before building:

```bash
cd tools
python -m codegen --data-dir ../data --output-dir ../generated
cd ..
```

## Build & Test

Configure, build, and run tests with CMake presets:

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

For cross-platform builds (WebAssembly / Arm64 / LoongArch64), see [tools/README.md](tools/README.md). For troubleshooting build issues, see [docs/troubleshooting.md](docs/troubleshooting.md).

## Writing a Good Bug Report or PR

- **Bugs & compatibility issues**: use our structured Issue Forms under `.github/ISSUE_TEMPLATE/`. Please attach only sanitized, minimal samples (no confidential data or commercial fonts).
- **Regression tests**: every bug fix should include a minimal test in `tests/abi/`, `tests/kernel/`, `tests/conformance/`, or the affected binding's test directory.
- **Security issues**: never open public issues — follow [SECURITY.md](SECURITY.md).

## Checks Before Submitting

Run the static policy gate before committing or opening a pull request:

```bash
python tools/check_policy.py
```

When modifying public headers, ABI exports, or `spec/openxml_v4.idl.yaml`, also run the boundary audit against your build directory:

```bash
python -B tools/audit_boundary.py --build build-release --library build-release/engine/openxml.dll
```

(On Linux/macOS, pass `build-release/engine/libopenxml.so` or `.dylib`.)

## Repository Rules

- **Do not edit `generated/` source files by hand.** Change `tools/codegen/*.py` or `spec/openxml_v4.idl.yaml` and regenerate.
- **No exceptions or RTTI inside `engine/`.** The core kernel compiles with `-fno-exceptions -fno-rtti` (`/EHs-c- /GR-`) and uses explicit error returns.
- **No direct `std::thread` inside `engine/`.** Use `ParallelWorkers`.
- **Keep third-party and protocol types out of `OpenXML::C`.** JSON/CBOR/MessagePack codecs live strictly in `protocol/l3_codec/`.
- **Conventional Commits**: use lowercase commit subjects `<= 72` characters with no trailing period, e.g. `fix(sheet): preserve cached values on unsupported formulas`.

## Community & Licensing

- Participation is governed by our [Code of Conduct](CODE_OF_CONDUCT.md).
- By submitting a pull request, you agree to the [Contributor License Agreement (CLA)](CLA.md) and confirm your contribution may be distributed under the repository's dual license ([LICENSE](LICENSE) and [LICENSE-AGPL-3.0](LICENSE-AGPL-3.0)). Optionally add a `Signed-off-by:` trailer (`git commit -s`) to certify provenance.
