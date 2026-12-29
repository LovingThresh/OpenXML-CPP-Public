# OpenXML-CPP Architecture Decision Records (ADR-001 – ADR-012)

**[English](architecture-decisions.md) | [简体中文](architecture-decisions.zh-CN.md)**

> **Status**: Ratified v4.x architecture decisions (paired with [architecture.md](architecture.md) and [c-abi-idl-spec.md](c-abi-idl-spec.md)).
> **Implementation status**: Single-boundary engine (`201` IDL ops, `126` pure-C exports, header-only C++23 `OpenXML::Fluent`, Python / Rust / TypeScript-Wasm bindings, and optional `OpenXML::Protocol`).

---

## Decision Index

| **ADR** | **Topic** | **Core Decision** | **Status** | **Target Release** |
| :--- | :--- | :--- | :--- | :--- |
| [ADR-001](#adr-001) | Single C ABI Boundary & 5-Root Isolation | Split 5 physical header roots; export only `OpenXML::C` pure C11 symbols | Implemented (126 C exports) | Core |
| [ADR-002](#adr-002) | L0 Schema Acyclic Split & Table-Driven Evolution | No public `openxml_schema.dll`; 4 domain-sliced DAG targets; future `.rodata` tables | Acyclic DAG verified; table evolution planned | Core |
| [ADR-003](#adr-003) | Single IDL & 3 C11 Payload Classes (A / B / C) | One-way generation from `spec/openxml_v4.idl.yaml`; uniform 8-byte pointer slots | 201/201 ops wired & verified | Core |
| [ADR-004](#adr-004) | Per-Part 4-State Mutex & Word 3-Layer IR | One canonical state per Part; `write_part_xml` fence; first-class `MarkerRegistry` | 4-state mutex in place; Word 3-layer IR v6.0 | v4.0 / v6.0 |
| [ADR-005](#adr-005) | Exception-Free C++23 & Pre-Allocated `noexcept` Rollback | `-fno-exceptions -fno-rtti`; WAL-before-mutate Undo | Implemented in `engine/` | Core |
| [ADR-006](#adr-006) | Write State Machine, Staged Publish & Modes | `ATOMIC` / `INCREMENTAL` / `DRY_RUN` / `BEST_EFFORT`; 3-state publish; composite idempotency | Implemented in v4.0 kernel | v4.0 |
| [ADR-007](#adr-007) | Hybrid Interval Formula Graph & Lock-Free Eval | Point + tile/row/col watchers + volatile bucket; `LAZY_IMMUTABLE` CAS slots | 132-fn eval in v4.0; interval graph v5.0 | v5.0 |
| [ADR-008](#adr-008) | Append-Only Dedup Pool, Epoch GC & View-Pin Limits | `SegmentedAppendPool<T,4096>`; compact ≥60k `xf`; `EnvControlBlock` unload guard | Pool & budgets in v4.0; Epoch GC v5.0 | v4.0 / v5.0 |
| [ADR-009](#adr-009) | Untrusted Input Security & Continuous Fuzzing | 100:1 inflation cap, no DTD/XXE, iterative Pull, linear-time regex | Implemented with libFuzzer harnesses | Core |
| [ADR-010](#adr-010) | `OpenXML Live` & Rendering View Contracts | Flat OPC + dual-factor fence; 7-level style/theme + closure `ChangeSet` | Flat OPC & 3-domain `ReadView` implemented | Core |
| [ADR-011](#adr-011) | Modular Feature Flags, Size Caps & Multi-Arch Matrix | 7+1 flags; 4 archs; 10 language SDKs on shared conformance suite | Wasm/Linux probes and TypeScript/Wasm Word preview verified | v4.0–v7.0 |
| [ADR-012](#adr-012) | 4-Release Evolution (v4.0–v7.0) & Reserved Slots | Additive ABI `4.0→4.3`; 4 reserved slots; 8 parallel engineering squads | Reserved slots frozen in ABI 4.0 | v4.0–v7.0 |

---

<a id="adr-001"></a>
### ADR-001: Single C ABI Boundary and Five-Root Physical Isolation

Separate the codebase into five physical header roots (`engine/l0_opc/include/`, `engine/l1_domain/include/`, `include/openxml/c/`, `include/openxml/fluent/`, `protocol/l3_codec/`). Aggregate private L0/L1 statically into `OpenXML::C` with `-fvisibility=hidden` and an explicit `.def` export list exposing only `openxml_*` C symbols. Retire direct external L0/legacy-L1 links; low-level inspection tools consume `OpenXML::C` package and read-only XML Pull cursors.

<a id="adr-002"></a>
### ADR-002: L0 Schema Acyclic Split, Domain Slicing, and Table-Driven Evolution

Schema auditing across 153 schemas showed cycles arose from 296 parents / 3,138 child accessors, 134 redundant `#include`s, 601 destructor edges, and 166 enum conversions. The build drops the 134 redundant includes, sinks 166 enum conversions into `l0_schema_enums`, lifts 3,138 accessors (and 505 destructor edges) into `l0_acc_{shared,word,sheet,deck}`, resolves the remaining 96 destructor edges on non-Unity objects, and removes `RESCAN`/`WHOLEARCHIVE`/`DllMain` registration. Do **not** ship a public `openxml_schema.dll`. Future table-driven evolution aims to replace generated DOM source pairs with compact `.rodata` metadata tables and `CompactXmlNode`.

<a id="adr-003"></a>
### ADR-003: Single IDL and Three C11 Payload Classes (Class A / B / C)

`spec/openxml_v4.idl.yaml` drives one-way generation of C11 headers, checked dispatch, optional L3 codecs (JSON/CBOR/MsgPack/MCP), binding skeletons, 4-arch `abi_layout_*.json`, and 5 negative test suites. Pointer fields use uniform 8-byte slots with explicit 4-byte Wasm32 padding. Payloads split into Class A (flat extensible structs with `present_bits`, `elem_stride`, unit suffixes), Class B (flat indexed node-pools), and Class C (arena-managed `openxml_result_t*`). See [c-abi-idl-spec.md](c-abi-idl-spec.md).

<a id="adr-004"></a>
### ADR-004: Per-Part 4-State Mutex and Word 3-Layer Persistent IR

Each Part URI resides strictly in one state: `RawCompressed`, `RawBytes`, `L0CompactDom`, or `L1DirectIR` (no dual mutable sources). `write_part_xml` on a hot Part upgrades savepoint baselines, switches atomically to `RawBytes`, and invalidates dependent caches. In v6.0, Word adopts a 128-block Rope + on-demand atom stream + first-class `MarkerRegistry` spanning bookmarks, comments, permissions, and tracked changes.

<a id="adr-005"></a>
### ADR-005: Exception-Free C++23 Core and Pre-Allocated `noexcept` Rollback

Compile private engine code with `-fno-exceptions -fno-rtti` (MSVC `/EHs-c- /GR-`), using `std::expected` and `EnvAllocator`-budgeted containers. Reserve Tier-2 Delta-Undo slots and copy old values *before* mutating so rollback performs zero allocations. Tier-2 → Tier-1 savepoint promotion builds private snapshots first. Ordinary OOM cleanly returns `Ready`; `Quarantined` is reserved for unrecoverable invariant corruption.

<a id="adr-006"></a>
### ADR-006: Write State Machine, Staged Publish, Execution Modes, and Idempotency

State machine: `Ready → Editing → (Restoring → Ready | Quarantined) | (Pending → Ready | Publishing) | (Publishing → Ready | Restoring)`. Complete all fallible allocations before `Publishing`; notify observers after releasing the write lock. Execution modes: `ATOMIC`, `INCREMENTAL`, `DRY_RUN`, and L3-only `BEST_EFFORT`. File publish reports `NOT_PUBLISHED`, `PUBLISHED`, or `OUTCOME_UNCERTAIN`. Composite idempotency key: `{ principal_id, session_epoch, doc_instance_id, client_idempotency_key }`.

<a id="adr-007"></a>
### ADR-007: Hybrid Interval Formula Graph, Dynamic Spill, and Lock-Free Evaluation

Three-tier dependency index: point map + 2D `RowTile`/row/column watchers (`=SUM(A:A)` = 1 watcher) + volatile/dynamic buckets. Edits go into `TxFormulaOverlay` with O(1) savepoint truncation. Four policies (`MANUAL`, `ON_PUBLISH`, `LAZY_IMMUTABLE`, `EXPLICIT_ONLY`); snapshots freeze clock and PRNG seed; `LAZY_IMMUTABLE` publishes computed blocks via lock-free atomic CAS state machines.

<a id="adr-008"></a>
### ADR-008: Append-Only Dedup Pool, Epoch GC, and View-Pin Limits

`SegmentedAppendPool<T, 4096>` pre-builds modified dedup index pages in `PreparePublish` and flips atomically in `Publishing` (zero allocations). Export compacts pools at `xf_count >= 60,000` (avoiding Excel's 65,490 limit); long-lived sessions run Epoch GC when `oldest_active_view_id >= gc_epoch` and dead ratio `>35%`. `EnvControlBlock` enforces 7 budgets, returns `OPENXML_ERR_ENV_BUSY` on premature destroy, and flags pinned views via `OPENXML_ERR_VIEW_PIN_BUDGET_EXCEEDED`.

<a id="adr-009"></a>
### ADR-009: Untrusted Document Security Baseline and Continuous Fuzzing

Reject duplicate normalized ZIP URIs and overlapping entries; `100:1` inflation cap + byte/entry caps; block `../` traversal; no automatic external I/O. Disable DTD/XXE in lexer; iterative explicit-stack XML Pull (default depth 256); zero-trust `<dimension>`/`w:tblGrid`; replace `std::regex` with linear-time NFA polled against `openxml_cancel_t`. Run 24/7 libFuzzer/AFL++ gates.

<a id="adr-010"></a>
### ADR-010: `OpenXML Live` Host Protocol and Rendering View Boundary

Support both `ZIP OPC` and `Flat OPC XML` containers plus `OPENXML_SESSION_FRAGMENT` selection sessions; dual-factor host fence `{ optional host_revision_token, mandatory canonical_range_sha256 }` and minimal `LivePatch`; never block on UI callbacks under locks. `openxml_render_view.h` exposes pre-resolved 7-level Word styles (including XOR toggle) and theme colors plus full dependency-closure `ChangeSet`.

<a id="adr-011"></a>
### ADR-011: Modular Build Flags, Binary Size Caps, and Multi-Arch Matrix

Build flags: `OPENXML_ENABLE_{WORD,SHEET,DECK,FORMULA,VALIDATOR,CRYPTO}`, `OPENXML_BUILD_PROTOCOL`, and `OPENXML_THREADING`. v6.0 size caps: single-domain Wasm gzip `<1.5 MB`, full Wasm `<4.5 MB`, native shared lib `<8 MB`. Verify x64, Arm64, LoongArch64, and Wasm32; prove Rust `Send`/`Sync` per handle with TSan; re-acquire JS `Uint8Array`/`DataView` after Wasm `Memory.grow`. All 10 language SDKs (Tier-1/2/3) share one conformance suite.

<a id="adr-012"></a>
### ADR-012: Four-Release Evolution (v4.0–v7.0), Reserved Slots, and Squad Boundaries

Maintain additive binary compatibility from ABI `4.0` to `4.3`. Reserve in `4.0`: `password_provider` + `OPENXML_ERR_ENCRYPTED_PACKAGE`, `has_digital_signatures`, `openxml_word_writer_t`, and `flight_recorder_hook`. Eight engineering squads (S1–S8) collaborate strictly across IDL and internal contract headers.
