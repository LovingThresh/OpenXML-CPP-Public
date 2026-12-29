# v4 Kernel Resource and Command Contracts

**[English](kernel-runtime.md) | [简体中文](kernel-runtime.zh-CN.md)**

C callers include `<openxml/c/openxml_abi.h>`. The interface is generated from `spec/openxml_v4.idl.yaml` (**201** operations, **126** pure-C exported symbols).

## Ownership and Concurrency

- Handles are opaque in-process generation tokens; they must not be dereferenced or persisted. The registry shards by handle type and generation so publication and revocation serialize with call entry inside a bucket. Read-only views enter concurrently, release the bucket lock once a strong reference is acquired, and hold it until exit. Re-entering after revocation returns `OPENXML_ERR_STALE_LOCATOR`. Callers remain responsible for keeping memory backing requests, receipts, and borrowed results alive for the duration of the call.
- `openxml_doc_borrow` captures the document root and published revision. Validate with `openxml_doc_check` before use; cross-document, stale-revision, or closed-document checks are rejected. Views, errors, results, and blob leases retain the environment independently.
- `openxml_env_budget` queries the seven IDL budget accounts. Allocation or reservation happens before mutation and is returned on release. Every lease accounts for both its pinned logical byte length and control block, even when physical storage is shared.
- When `openxml_env_destroy` returns `OPENXML_ERR_ENV_BUSY`, the environment remains usable. Hosts must stop new entries, wait for worker threads, release all derived objects, retry destroying all environments, and confirm `openxml_can_unload()` returns `1` before unloading. This gate does not intercept the OS loader.
- Errors are inspected through `openxml_error_detail` (paths are read-only byte slices). Handle by IDL category, stage, and retryability, then call `openxml_error_release`. If error allocation fails, the original status code is preserved. Cancellation tokens are monotonic flags set from any thread in the same environment with no callbacks; cancelling an already-committed operation does not roll back the published revision.

## Recording and Replay

Call `openxml_env_record(env, 1)` before creating documents. Each document independently captures validated commands, nested pools, strings, strided slices, status codes, and revisions. Deep copies of inputs are charged to the `undo` account; when over budget, the command is not executed. Cancelled or resource-rejected attempts are omitted from the log. `openxml_doc_replay(source, &copy)` creates an independent document in the same environment, re-dispatches commands in order, and verifies statuses and revisions. Recordings may contain document text, remain in-process only, and are freed with the document.

## Package and Resources

`openxml_doc_open_zip` checks the ZIP directory, canonical names, declared sizes, and expansion ratios. It retains immutable frames and reads the content types, root relationships, and conventional main parts. With no root relationships it checks all XML. Other declared XML can defer length, CRC, and XML safety checks until read or until the original is inspected before its first replacement. Build with `OPENXML_STRICT_ZIP_OPEN=ON` to inspect all XML on open. Use `openxml_package_validate` to verify all frames, including binary CRCs. Saving can pass through unvisited frames.

The part table hashes canonical URIs and compares complete keys. Forks share the index until a directory mutation. Each slot holds a compressed frame, raw bytes, a compact node index, or a direct range index. Failed promotion preserves the previous representation. Views and drafts from one ZIP share a single cache entry keyed by original directory ordinal. It retains at most one verified inflated payload of up to 8 MiB. Each call releases its decompression scratch. Pinned views account for the largest eligible cache entry.

`openxml_doc_part` and `openxml_doc_save_zip` return independent `openxml_blob_lease_t` handles. Memory returned by `openxml_blob_data` stays valid until the lease is released, even after closing the document. Shared frames deduplicate by SHA-256 plus byte-for-byte equality and drop from the index when the final reference is released. Large chunks on Windows prefer the OS SHA-256 provider with a portable fallback. Private edit chunks charge to `private_chunks`, bypassing hashing and shared indexing; independent writes are charged separately even with identical bytes, while clones, views, and savepoints share those immutable chunks by reference.

Saving rebuilds the ZIP directory and copies untouched compressed payloads verbatim without guaranteeing identical container headers, timestamps, or extra fields. Dirty XML parts compress with reused `DeflateSession` instances (parallel chunked 1 MiB blocks for parts `>= 4 MiB`, parallel across multiple dirty parts). Assembly buffers (plus block headers) charge to `staging` first; path-only `copy_package` streams via `ZipPlan` without allocating a contiguous archive buffer. Cancellation and budget failures release staging buffers.

## Fixed Read Views and Projection Invalidation

`openxml_view_acquire` pins the published instance, revision, part directory, and data pools under the document lock. Directory pages hold 32 slots; transactions copy only the page table and detach touched pages on first write. Read views share published directories directly and read without acquiring the document lock. `openxml_view_part` can still obtain independent leases after closing the document. Prototype synthetic documents use `openxml_view_snapshot` (pass null pointer and zero capacity to query required bytes); calling it on an opened package returns `OPENXML_ERR_UNSUPPORTED_REQUIRED`.

Each view charges its retained logical size to `pinned_views` (control block, page/index capacities, change entries, and referenced immutable data; compressed frames count at stored size). Two views sharing one revision each pay independently. Overflow returns `OPENXML_ERR_VIEW_PIN_BUDGET` with null output, leaving existing views valid. `openxml_doc_view_pins` reports active view count, oldest view token (diagnostic only, not ordered), pinned revision, and lag behind the current revision. After `openxml_view_release`, budget returns when the last active reader exits.

Pass an older view's `openxml_view_borrow` to a newer view's `openxml_view_changes`. Cross-instance or future revisions return `OPENXML_ERR_STALE_LOCATOR`; identical revisions return `NONE`. Each root records only the direct changes from the most recent publish, ordered by part URI, generation, and reason (deduplicated per part). Entry URIs borrow from the newer view and must be copied or consumed before release.

- `PARTS` means consumers may re-read and rebind only the listed parts. Covers single literal RGB edits in Word body/slides as well as Deck master/layout/theme writes and cloned-layout exact dependency-closure invalidation (unrelated parts stay valid). Identical plain-text fingerprints still require redrawing.
- `DOCUMENT` requires a full-document re-read (shared styles, theme, master, relationships, content changes, unknown dependencies, or revision gaps). Entries list direct causes only; an empty list may still require full re-read.
- `count` is total reportable entries and `reported` is written entries. Query with zero capacity first; treat `truncated` as `DOCUMENT` or re-query on the same view with sufficient capacity.

## Flat OPC and Selections

`openxml_doc_open_flat` accepts UTF-8 Flat OPC XML: `OPENXML_SESSION_PACKAGE` for full packages, `OPENXML_SESSION_FRAGMENT` for Word selections (query with `openxml_doc_session`). Selections require `/word/document.xml` with a Word document root and single direct body; writes target only that part while styles and context remain read-only. Save via `openxml_doc_save_flat` or `openxml_doc_save_zip`; release results via blob-lease rules.

Reading parses containers by namespace, restores inherited declarations on standalone XML parts, checks content types, and decodes binaries strictly. ZIP-exported Flat OPC stores original content-type manifests, BOMs, and XML declarations in ignorable `ox-manifest` and `ox-prolog` processing instructions, both re-validated as untrusted input. Third-party tools dropping them may still reconstruct manifests by part type but can lose exact original manifest/prolog bytes. Round-trip comparison checks unpacked part contents; media routed through Flat OPC does not promise identical compression encoding.

## Isolated Writes and Publication

1. `openxml_tx_begin(doc, &borrow, &tx)` checks the expected revision and acquires exclusive write ownership (an empty expected revision starts from the current root). Concurrent reads and saves continue seeing the published revision; `openxml_view_acquire` pins that revision.
2. On existing packages, use `openxml_tx_write_xml` to replace existing XML parts or `openxml_cmd_exec` to invoke all 201 wired Package / Word / Sheet / Deck commands. Without a transaction, each write command commits implicitly.
3. `openxml_tx_savepoint` returns monotonically increasing IDs. `openxml_tx_rollback_to` reverts to that point and consumes later IDs and recorded entries. Local raw XML text edits retain the pre-edit reference per part; structural changes rebuild savepoint page directories privately before discarding local undo state.
4. `openxml_tx_prepare` completes validation, pool indexing, and changeset construction, returning a candidate ID and entering `Pending`. `openxml_tx_publish` verifies candidate ID, baseline, and write permissions, swapping the root with zero allocations under the document lock. A mutating transaction advances revision by exactly one. Incorrect candidate IDs allow retry with the right ID. `openxml_doc_restrict_writes` tightens permissions monotonically and blocks prepared candidates from bypassing it.
5. Failed execution or prepare discards the candidate. Callers may call `openxml_tx_rollback`; every path must call `openxml_tx_release`. Ordinary budget exhaustion or cancellation permits opening a new transaction. If recovery detects a corrupted published root, the document enters `Quarantined` while existing pinned views stay readable. Query state and revision via `openxml_doc_state`.

## Sheet Batch Read/Write

Include `<openxml/c/openxml_sheet_fast.h>` for C11 inline wrappers sharing IDL validation and handles. Workbook path is `xl/workbook.xml`; locate sheets via zero-based `sheet:0` indices or sheet names (unknown locators do not fall back; synthetic docs accept only `sheet:0`).

- `openxml_sheet_matrix_anchor` accepts a single A1 address (leaving the request untouched on failure). Direct requests use zero-based coordinates up to `(1048575, 16383)`, positive dimensions, and row-major slices matching the rectangle (aligned strides allowed).
- `openxml_sheet_write_matrix` supports cancellation. Dimension, slice, enum, or UTF-8 preflight failures reject the entire command. Execution failures set `failed_index0` to the first bad element: implicit `ATOMIC` rolls back everything, `INCREMENTAL` commits only the valid prefix, `DRY_RUN` commits and records nothing. Explicit transactions roll back wholesale on command error. On success, `failed_index0 == UINT64_MAX`.
- Unstyled `BLANK` skips the existing value. Empty string, zero, and `false` remain distinct. Existing styles are preserved unless an existing `xf` is specified. Text writes use `inlineStr`. Formulas may include a leading `=` and validate emptiness, quotes, and parentheses.
- `openxml_sheet_read_matrix` reads up to `1,048,576` cells from a pinned view. Use `openxml_result_as_value` to obtain revision and 2D `rows` (`NIL`/`NUMBER`/`BOOL` for blank/number/bool; `TEXT` for strings, error literals, and `=` formulas). Read string pool by byte length and call `openxml_result_release`. Pass `include_style_id` to retrieve matching `style_ids`.
- `append_rows` appends a rectangular block after the last physical row (rejects whole batch on overflow). `clear_range` supports `contents`, `formats`, and `all`. `copy_range` copies a pre-copy snapshot to a single anchor in the same sheet (shifting relative A1 refs by default; value-only copies use cached formula values).
- Content edits intersecting declared array, shared-formula, or data-table ranges return conflict. The v4.0 kernel supports 132 formula functions/aliases, array literals, `SUMIFS`/`XLOOKUP`/`FILTER`/`UNIQUE`/`NPV`/`XIRR`/`SUMPRODUCT`/`TEXT` evaluation, four-part pivot table maintenance, and chart read/update symmetry (preserving cached values on unknown functions). Sparse `RowTile` column arenas, hybrid interval formula graphs, and lock-free `LAZY_IMMUTABLE` evaluation evolve in v5.0.

## XML Events and Memory

Pointers returned by `XmlPull::next()` (name, attributes, decoded values) stay valid only until the next pull. Short expanded names are cached and invalidated on namespace push/pop. Plain attributes borrow input bytes directly; short prefixed names and escaped values use internal buffers. More than 32 attributes or oversized expanded names/decoded values draw from `decompress` on demand. Tags accept at most 4,096 attributes including namespace declarations. Default namespaces apply only to elements; attribute uniqueness uses expanded names.

[Kernel benchmarks and re-run instructions](../../tests/bench_kernel/README.md) cover save latency, peak RSS, per-pull allocations, and concurrent reads.

## Streaming Differential Validation

Passing null as the second argument to `openxml_doc_validate` validates the published revision; passing an active transaction validates its draft. On open, diagnostics are recorded per part as a multiset keyed by canonical part URI, expanded element/attribute name, child index, and error type — duplicate errors match one-for-one. The baseline stays fixed until reopen; fixing an old error never cancels out a new one, and shifting node positions can report an old error as introduced.

`historical`, `current`, and `introduced` are always complete counts. Pass zero capacity to fetch counts only; `reported` and `truncated` describe written entries. Introduced errors during prepare return `OPENXML_ERR_VALIDATION`. Detail `path_id` holds a shortened fingerprint while internal comparison uses the full fingerprint.

At build time `tools/stream_schema.py` extracts unambiguous required fields, scalar types, enumerations, and simple child sequences from repository schemas. Shared expanded names intersect common constraints; open extensions, complex choices, and cross-part semantics still require dedicated validators. Parsing independently limits XML depth, attribute counts, worksheet coordinates, and table column metadata without trusting declared `<dimension>` for pre-allocation.

See [`samples/`](../../samples/README.md) for standalone C and C++ verification examples.
