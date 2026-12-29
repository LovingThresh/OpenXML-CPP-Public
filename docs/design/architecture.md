# OpenXML-CPP Architecture Specification (v4.x)

**[English](architecture.md) | [简体中文](architecture.zh-CN.md)**

> **Implementation status**: Single-boundary engine (`201` IDL operations, `126` pure-C exports, header-only C++23 `OpenXML::Fluent`, Python / Rust / TypeScript-Wasm bindings, and optional `OpenXML::Protocol`). See [architecture-decisions.md](architecture-decisions.md) (`ADR-001`–`ADR-012`), [c-abi-idl-spec.md](c-abi-idl-spec.md), and `spec/openxml_v4.idl.yaml`.

---

## 1. Role and Boundaries

**OpenXML-CPP** is a standalone, cross-platform native OOXML document engine. It handles OPC ZIP and Flat OPC XML containers, untrusted-input defense, typed domain editing, formula evaluation, bounded streaming, fixed-revision concurrent read views, differential ECMA-376 validation, atomic transactional rollback, and lossless round-trip saves.

It has **no runtime or compile-time dependency** on Microsoft Office, COM, VSTO, Office.js, WPS, or the .NET Open XML SDK. It runs on desktop, server, mobile, Arm64 / LoongArch64 platforms, browser WebAssembly, and WASI / serverless sandboxes.

| Owned by OpenXML-CPP Core Engine | Owned by External Apps & Companion Projects |
| :--- | :--- |
| OPC ZIP / Flat OPC XML I/O, compressed-stream pass-through, relationships, content types | GUI, editor interactions, user authentication, multi-tenant business workflows |
| Untrusted-document safety (ZIP bombs, duplicate entries, XXE, recursion depth, ReDoS) | Layout, text shaping, rasterization, and PDF output (external rendering engines) |
| Word / Excel / PowerPoint typed editing, OMML AST, formula engine, streaming I/O | Office.js / WPS / UNO / ONLYOFFICE host UI and save timing (**OpenXML Live**) |
| 7-level style & theme-color resolution, dependency-closure `ChangeSet`, MVCC read views | Document diff workflows, translation orchestration, review UI (**OpenXML-Workbench** / **DocGraph**) |
| Transactions, nested savepoints, lossless round-trip, staged publish, stable C ABI | LLM prompt orchestration, IM bot gateways, cloud job queues |

---

## 2. System Topology and Dependency Direction

OpenXML-CPP targets a **single binary boundary**: a private, exception-free C++23 core engine exposed strictly through **`OpenXML::C` v4.x**, with parallel thin consumers layered on top. Dependencies flow strictly downward.

```text
+===================================================================================+
|                     External Ecosystem & Parallel Thin Shells                     |
|                                                                                   |
|  [OpenXML::Fluent]     [OpenXML::Protocol (opt L3)]    [Native SDKs & CLI]        |
|  Header-Only C++23     JSON / CBOR / MsgPack / MCP     Py / Rust / TS-Wasm / C#   |
|  (Workbench/DocGraph)  (AI Agent / declarative RPC)    Go / Java / Swift / ArkTS  |
|                                                                                   |
|  [Rendering Consumers]   [Live Host Adapters]          [Single-File Native CLI]   |
|  Multithreaded layout  Office.js / WPS / UNO / ONLY    Zero-Python static binary  |
+=========================================+=========================================+
                                          |
                     Single Stable Binary Boundary: OpenXML::C (ABI 4.x)
                     - Pure C11 headers, 100% domain capability with zero JSON
                     - 126 exported C symbols (v4.0 kernel), compiler/CRT/language-stable ABI
                                          |
                                          v
+===================================================================================+
|           Private C++23 Core Engine (-fno-exceptions -fno-rtti -fvisibility=hidden)|
|                                                                                   |
|  +-----------------------------------------------------------------------------+  |
|  | L1 Domain, Transaction & Concurrency Kernel (engine/l1_domain)              |  |
|  |  - Unified Doc handle + write state machine + HybridTxEngine (COW / Undo)   |  |
|  |  - SegmentedAppendPool<T,4096> (SST / StyleSheet two-phase noexcept + GC)   |  |
|  |  - Per-Part 4-state mutex + Word/Deck 3-layer IR + Sheet sparse Arena       |  |
|  |  - Hybrid interval formula graph + Spill + lock-free MVCC ReadView          |  |
|  +--------------------------------------+--------------------------------------+  |
|                                         | One-way internal dependency             |
|                                         v                                         |
|  +-----------------------------------------------------------------------------+  |
|  | L0 OPC, Security Sandbox & Schema Engine (engine/l0_opc — acyclic DAG)      |  |
|  |  - Safe ZIP / Flat OPC XML / raw pass-through / content-addressed BlobStore |  |
|  |  - Iterative XML Pull / streaming ECMA-376 diff validator / linear regex    |  |
|  |  - Domain-sliced Schema (v4.0 acyclic DAG -> v6.0 .rodata table-driven)     |  |
|  +-----------------------------------------------------------------------------+  |
+===================================================================================+
```

### Five Physically Isolated Header Roots

Build-system `PRIVATE` flags alone cannot prevent relative-path includes across a shared `include/` root. The repository separates **five physical roots**, enforced in CI with zero cross-layer violations:

1. `engine/l0_opc/include/` — internal to `engine/l0_opc` and allow-listed `engine/l1_domain` headers only.
2. `engine/l1_domain/include/` — visible to `engine/c_api` only.
3. `include/openxml/c/` — **sole installed public binary contract** (pure C11).
4. `include/openxml/fluent/` — Header-Only C++23 RAII wrapper; may `#include <openxml/c/...>` only.
5. `protocol/l3_codec/` — optional codec library linking **only** `OpenXML::C`.

---

## 3. Single Binary Boundary: `OpenXML::C` v4.x and Single-Source IDL

**`spec/openxml_v4.idl.yaml`** is the single editable interface definition, generating one-way:
- `include/openxml/c/*.h` (pure C11, zero JSON, **126** exported C symbols across **201** operations) and checked dispatch table;
- `protocol/l3_codec/` (JSON / CBOR / MsgPack / MCP catalog when `OPENXML_BUILD_PROTOCOL=ON`);
- Multi-language binding skeletons, 4-arch `abi_layout_*.json` (`x64`, `Arm64`, `LoongArch64`, `Wasm32`), and 5 ABI negative test suites.

### Ten Orthogonal Public C Headers

| Header | Responsibility |
| :--- | :--- |
| `openxml_abi.h` | ABI `4.x` macros, uniform 8-byte pointer slots, `openxml_tribool_t`, `openxml_str_t`, `elem_stride` slices |
| `openxml_error.h` | Non-TLS `openxml_error_detail_t` (category, path, stage, retryability, owning free) |
| `openxml_env.h` | Ref-counted `openxml_env_t` (7 memory budgets, unload guard, `FlightRecorder` hook), `openxml_cancel_t` |
| `openxml_doc.h` | Root `openxml_doc_t`, `openxml_tx_t`, nested savepoints, `openxml_stage_t`, idempotency keys, Flat OPC |
| `openxml_blob.h` | Content-addressed `BlobStore` and detached `openxml_blob_lease_t` (zero Base64) |
| `openxml_commands.h` | IDL-generated typed commands via `openxml_cmd_exec` / `openxml_cmd_exec_batch` |
| `openxml_stream.h` | O(1)-memory streaming cursors: Excel read/write, `WordStoryReader`, `SlideReader`, `WordStreamWriter` |
| `openxml_sheet_fast.h` | Matrix fast path (`ATOMIC` / `INCREMENTAL` / `DRY_RUN`), deduplicated `xf`, formula policy & deps |
| `openxml_render_view.h` | Fixed-revision MVCC `openxml_read_view_t`, pre-resolved 7-level style/theme, dependency-closure `ChangeSet` |
| `openxml_session.h` | Live/L3 session bridge (`Take` / `Attach`), permission intersection, dual-factor host fence, `LivePatch` |

### Three Orthogonal C11 Payload Classes

1. **Class A (Flat Extensible Command)**: `openxml_hdr_t` + `uint64_t present_bits[N]`, no by-value nesting of extensible structs, explicit unit suffixes (`_emu`, `_pt100`, `_pct100k`, `_row0`, `_col0`, `_rgba8`).
2. **Class B (Flat Indexed Node-Pool)**: Contiguous POD `nodes[]` (preorder `parent_idx < self_idx`), `utf8_pool`, and `props_pool` for recursive trees (OMML AST, DrawingML groups, template dicts).
3. **Class C (Arena-Managed Result Handle)**: Opaque `openxml_result_t*` backed by an `env`-accounted bump arena; read-only flat slice accessors freed in O(1) via `openxml_result_release()`.

---

## 4. Private Core Engine Architecture

Compiled with **`-fno-exceptions -fno-rtti`** (MSVC `/EHs-c- /GR-`), using `std::expected<T, InternalError>` and fallible `EnvAllocator`-tracked containers (`ox::Vec`, `ox::FlatMap`, `ox::Arena`).

### 4.1 End-to-End Data Flow

```text
  Input (ZIP / Flat OPC / memory / stream)
    |
    v
[1. Safe unpack & zero-decompress directory (l0_base)]
    |-- Reject duplicate Part URIs / overlapping ZIP / traversal / >100:1 inflation
    |-- Every Part starts in State 0: RawCompressed (zero decompress, fast open)
    v
[2. On-demand materialization (Per-Part 4-state mutex, no dual source)]
    |-- Untouched Part / media  ---> stays RawCompressed / BlobStore (pass-through)
    |-- Non-hot standard XML    ---> L0CompactDom (acyclic DAG -> table-driven)
    |-- Hot Part (sheet/doc/sld)---> iterative Pull-XML straight into L1DirectIR
    v
[3. Transactional writes (HybridTxEngine)]
    |-- Tier-1 (normal Parts): Part-COW immutable topology clone
    |-- Tier-2 (large blocks): WAL pre-allocate + noexcept Delta-Undo
    |-- Pools (SST/xf): SegmentedAppendPool<T,4096> + PreparePublish dedup pages
    v
[4. Atomic publish point (Publishing — strictly noexcept, zero allocation)]
    |-- Single atomic root pointer swap (R7 -> R8): Topology + Pools + Formulas + MVCC
    |-- Dispatch observers after releasing write lock; V7 readers run lock-free
    v
[5. Staged persistence (Stage -> Finalize)]
    |-- Differential streaming schema validation (truncation never hides new errors)
    |-- Unchanged compressed frames + untouched IR slices pass through verbatim
    |-- Same-dir temp file + expected SHA-256 + atomic replace (3-state receipt)
```

### 4.2 L0 Packaging, Security Sandbox, and Acyclic Schema (`engine/l0_opc`)

ZIP + Flat OPC XML containers, content-addressed `BlobStore` with compressed-frame pass-through, acyclic domain-sliced Schema DAG (`l0_schema_enums` + `l0_acc_{shared,word,sheet,deck}` eliminating `RESCAN`/`WHOLEARCHIVE`/`DllMain`), initialized explicitly via `std::call_once` inside `openxml_env_create()`, evolving in v6.0 to `.rodata` tables (`≤2.5 MB`) + 32-byte `CompactXmlNode`.

### 4.3 Per-Part 4-State Mutex and Domain Persistent IR (`engine/l1_domain`)

| Part State | Applies To | Memory & Serialization |
| :--- | :--- | :--- |
| **`State 0: RawCompressed`** | All untouched parts & media | Holds ZIP compressed frame ref & CRC; zero decompress; pass-through on save |
| **`State 1: RawBytes`** | Unknown parts & `write_part_xml` results | Raw UTF-8 / binary slice; escape-hatch writes atomically switch & invalidate |
| **`State 2: L0CompactDom`** | Non-hot XML (`styles`, `theme`, `charts`, `comments`, `settings`) | Compact metadata DOM preserving full schema & unknown extensions |
| **`State 3: L1DirectIR`** | Hot parts (`sheet*.xml`, `document.xml`, `header/footer*.xml`, `slide*.xml`) | Populated directly from iterative XML Pull bypassing L0 DOM; streams XML on save |

- **Sheet sparse column Arena (v5.0)**: 256-row immutable `RowTile` chunks with SoA vectors (`cell_kind`, `payload_u64`, `style_xf`, `dirty_flags`) plus sparse sidecars.
- **Word 3-layer persistent IR (v6.0)**: Layer 1 chunked Block Rope (128 blocks/chunk, `stable_uid` aligned to `w14:paraId`, untouched blocks preserve raw XML bytes) + Layer 2 on-demand atom stream + Layer 3 first-class `MarkerRegistry` spanning bookmarks, comments, permissions, and revisions.
- **Deck chunked slide IR (v6.0)**: per-slide independent chunks with flat Arena shape trees.

### 4.4 Transaction State Machine, Dedup Pools, and Execution Modes

```text
[*] --> Ready
Ready --> Editing        : permission intersection + generation + budget checks pass
Editing --> Restoring    : error / cancel / dry_run (WAL guarantees noexcept rollback)
Restoring --> Ready      : clean restore (retired IDs never recycled in same epoch)
Restoring --> Quarantined: unrecoverable invariant corruption (existing ReadViews stay safe)
Editing --> Pending      : stage freezes CandidateId (invisible to normal readers)
Pending --> Ready        : candidate discarded / rejected / expired
Pending --> Publishing   : base revision, permissions & candidate integrity re-verified
Editing --> Publishing   : direct commit (all fallible allocations completed beforehand)
Publishing --> Ready     : single noexcept root swap (R7 -> R8), observers notified unlocked
```

- **Execution modes**: `ATOMIC`, `INCREMENTAL`, `DRY_RUN`, and L3-only `BEST_EFFORT`.
- **Pools**: `SegmentedAppendPool<T, 4096>` pre-builds dedup index pages in `PreparePublish`; export compacts at `xf_count >= 60,000` (avoiding Excel's 65,490 limit); Epoch GC runs when `oldest_active_view_id >= gc_epoch` and dead ratio `>35%`.
- **Hybrid Formula Engine (v5.0)**: Point edges + 2D `RowTile`/row/column watchers + volatile/dynamic buckets; `TxFormulaOverlay` with O(1) savepoint rollback; `MANUAL / ON_PUBLISH / LAZY_IMMUTABLE / EXPLICIT_ONLY` policies with lock-free CAS evaluation slots.
- **Staged Publish & Lossless Round-Trip**: File publish returns explicit `NOT_PUBLISHED / PUBLISHED / OUTCOME_UNCERTAIN`; differential ECMA-376 validation prevents truncation from masking new errors; unchanged parts preserve exact bytes/compressed streams.

---

## 5. External Consumption, Modular Builds, and Export Strategy

### 5.1 CMake Targets

```cmake
find_package(OpenXML CONFIG REQUIRED)
target_link_libraries(my_renderer PRIVATE OpenXML::C)            # Pure C / FFI / Render
target_link_libraries(my_workbench PRIVATE OpenXML::Fluent)      # Header-Only C++23
target_link_libraries(my_agent_gateway PRIVATE OpenXML::Protocol)# Optional L3 codecs
```

### 5.2 Ending the C++ DLL Export Cliff

The single-boundary library hides all C++ symbols (`-fvisibility=hidden` + explicit `.def`) and exports only **`126` pure-C symbols**, keeping the binary surface compact and ABI-stable across compiler upgrades.

### 5.3 Orthogonal Build Feature Flags

| Build Flag | Purpose |
| :--- | :--- |
| `OPENXML_ENABLE_WORD` / `SHEET` / `DECK` | Single-format slicing (disabled nodes preserve bytes via `OpaqueUnknownXmlElement`) |
| `OPENXML_ENABLE_FORMULA` / `VALIDATOR` / `CRYPTO` | Optional formula evaluation, ECMA-376 validator, or crypto/signing modules |
| `OPENXML_BUILD_PROTOCOL` | Off = zero JSON/CBOR symbols; On = builds separate `OpenXML::Protocol` |
| `OPENXML_THREADING` | `OFF` folds locks/atomics to zero-cost single-threaded mode (Wasm/Workers) |

---

## 6. Security Baseline, Resource Governance, and Source Ownership

Default-enabled in `l0_base`: reject duplicate normalized ZIP URIs and overlapping archives, `100:1` inflation cap + total-byte/entry caps, block `../` traversal, never auto-fetch `TargetMode="External"`, disable DTD/XXE in lexer, 100% iterative explicit-stack XML Pull (default depth 256), zero-trust `<dimension>`/`w:tblGrid`, linear-time regex (no `std::regex`) with `openxml_cancel_t` polling.

`openxml_env_t` uses an atomic ref-counted control block tracking 7 memory budgets (`shared_baseline`, `private_chunks`, `undo`, `staging`, `decompress`, `pinned_views`, `blob_leases`); `openxml_env_destroy()` returns `OPENXML_ERR_ENV_BUSY` while child leases exist, and runaway old views trigger `OPENXML_ERR_VIEW_PIN_BUDGET_EXCEEDED`.

```text
OpenXML-CPP/
├── spec/openxml_v4.idl.yaml     # Single editable interface truth
├── include/openxml/c/           # [Root 1] Sole public pure-C11 binary headers (ABI 4.x)
├── include/openxml/fluent/      # [Root 2] Header-Only C++23 RAII (depends only on c/)
├── protocol/l3_codec/           # [Root 3] Optional codecs (links only OpenXML::C)
├── engine/
│   ├── l0_opc/                  # [Root 4] Packaging, sandbox, Flat OPC, BlobStore, Schema
│   ├── l1_domain/               # [Root 5] Doc, HybridTx, MVCC, pools, Word/Sheet/Deck
│   └── c_api/                   # OpenXML::C glue, dispatch table & single .def export
├── bindings/                    # Multi-language SDKs (Python/Rust/TS-Wasm/C#/Go/Java/...)
├── cli/                         # Zero-Python single-file native CLI
├── tools/                       # IDL compiler, schema codegen, layer/boundary audits
├── tests/                       # Fault injection, conformance vectors, ABI & fuzz suites
└── docs/                        # Normative docs & internal/design-archive/
```

---

## 7. Evolution Continuity (`v4.0 → v7.0` behind ABI `4.x`)

| Release | C ABI | Engine Focus |
| :--- | :--- | :--- |
| **Single-Boundary Baseline** | `0.4.2` | **201 IDL ops / 126 C exports**: isolated object graph, acyclic schema DAG, IDL-generated pure-C + optional `OpenXML::Protocol`, Flat OPC, HybridTx, Live session bridge, header-only C++23 Fluent, Python / Rust / TS-Wasm bindings |
| **v5.0** | `4.1.0` | Sheet `RowTile` sparse Arena, hybrid interval formula graph, Spill, lock-free `LAZY_IMMUTABLE`, `WordStreamWriter`, Epoch pool GC, Tier-2 SDKs |
| **v6.0** | `4.2.0` | Word/Deck 3-layer persistent IR, `.rodata` table-driven schema (delete 4,502 generated DOM pairs), `<5ms` Render redraw, `<1.5MB` single-domain Wasm |
| **v7.0** | `4.3.0` | Optional `openxml_collab.h`: `w14:paraId` CRDT merge, Agile encryption & XMLDSig, semantic Diff/Patch, `FlightRecorder` multi-agent sandbox |
