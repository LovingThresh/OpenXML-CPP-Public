# OpenXML-CPP SDK Contracts

**[English](sdk-contracts.md) | [简体中文](sdk-contracts.zh-CN.md)**

## Purpose

This document records the long-lived contract decisions for OpenXML-CPP.

## Validation

- Validation aggregates errors and warnings; warnings do not invalidate a
  result by themselves.
- `FileFormatVersion` participates in element, attribute, particle, and Part
  constraint checks.
- Markup Compatibility processing validates `Ignorable`, `MustUnderstand`,
  `ProcessContent`, preserve directives, and `AlternateContent` behavior.
- Validation metadata uses namespace/name IDs, compact sorted records, and
  shared string pools rather than repeated schema strings.
- Validation locations are owning snapshots and never depend on the lifetime of
  a DOM pointer.
- Child-count metadata accounts for enclosing particle repetition and choices,
  including version changes. Per-child bounds do not replace full grammar checks.
- Unused relationship and markup-compatibility namespaces need not be declared
  on a document root. Paired comment and permission markers share an ID; their
  matching end markers are not duplicate definitions.

## ZIP entry reads

Reading an entry checks the actual byte count and the entry-close result,
including CRC verification for empty entries. Reads use bounded chunks and do
not allocate the declared uncompressed size up front.

`OpenSettings::packageReadLimits` applies before loading package metadata, to
Word, Excel, and PowerPoint file and seekable-stream opens. Defaults are 1 GiB
of archive input, 256 MiB per uncompressed entry, 1 GiB summed uncompressed
entry sizes, and 100,000 physical entries. Metadata and unused entries count.
Zero disables an individual budget. Fluent and C opens use these defaults;
custom limits currently require the C++ packaging API.

The ZIP directory is checked before payload decompression; actual entry output
must also match its declared size. Repeated Part reads do not consume the sum
again. Streams are staged in 64 KiB chunks. Saving retains the opening policy
when rereading the source, and fails if that source cannot be read safely.
`PackageError::ResourceLimitExceeded` propagates through Fluent to the C status
`OPENXML_E_RESOURCE_LIMIT` and its structured resource error.

These are package input limits, not limits on DOM overhead, processing time,
output generation, or concurrent requests. XML reader limits and the legacy
`maxCharactersInPart` check remain separate.

## Package metadata integrity

Present content-type and root-relationship entries must pass ZIP integrity and
XML parsing checks before file, stream, or template opening succeeds. Malformed
entries are not treated as absent. Clones open the copied archive for reading,
load its metadata, and retain the source read limits.

Relationship loading rejects duplicate IDs, missing required attributes, and
unknown target modes. IDs remain opaque strings; numeric suffixes are only safe
hints for generating a new, non-colliding ID. Mutated relationship and content-type
XML escapes attribute values; unchanged relationship XML retains its original
bytes. These checks do not claim complete OPC or OOXML conformance validation.

## XML streaming

### DOM and Part read limits

`OpenSettings::xmlReadLimits` applies to main Part preflight, lazy XML Part loads,
relationship/content-type metadata and stream `FeedData`. Defaults are 256 MiB
input, depth 128, 1,000,000 XML nodes and 1,000,000 attributes; zero disables that
individual limit. `XmlReader` also accepts `XmlReadLimits` directly. The byte
check precedes parsing; structural limits are checked iteratively after pugixml
parsing and before recursive SDK DOM construction. This bounds accepted trees,
not total parser memory. Save checks DOM depth/counts before recursive
serialization and validates the resulting XML against the same limits.

Opening checks the main payload and its relationships while preserving lazy SDK
DOM loading. A referenced missing Part, corrupt ZIP payload, malformed XML and a
resource limit failure are distinct failures; only a newly created Part can have
no stored payload. A failed lazy load blocks save until repaired explicitly.
`FeedData` validates before replacing the current root. Binary Parts do not need
to parse as XML. The older `maxCharactersInPart` remains a separate load/feed
limit; it is not used to eagerly materialize the main Part on open.

`OpenXmlPartReader` provides pull-style events with input-byte, depth, event,
and cancellation limits. Stream ingestion is chunked and bounded. The current
pugixml backend still retains the parsed XML tree, so the implementation does
not claim constant-memory parsing.

`OpenXmlPartWriter` writes directly to `std::ostream`. It supports document and
fragment conformance, output-byte, depth, event, and cancellation limits,
namespace scope management, event-atomic start tags, and observable progress.
`WriteElement` traverses normal DOM nodes as writer events rather than first
materializing the complete subtree through `GetOuterXml()`.

`Close()` reports incomplete structure and flush failure. Destructors perform
best-effort cleanup and never carry commit semantics.

## Structured errors

All new core operations use `diagnostics::ErrorInfo` as the owning error
envelope. It contains stable domain and category codes, original subsystem code,
message, operation, detail, source location, retryability, and nested causes.

C++ exceptions preserve this payload through `diagnostics::ErrorException`.
The C ABI exposes stable status values and last-error views without exporting
STL exception constructors as a cross-compiler ABI contract.

## Package graph mutation

- Removing a Part removes incoming internal relationships and invalidates
  relationship caches before save.
- Deleted Part URIs remain tombstoned so stale cached objects cannot silently
  reappear.
- Same-URI replacement rebinds the package graph to the replacement object.
- Package save uses a temporary file and atomic replacement where supported.
- Relationship mutation and Part mutation either complete coherently or expose
  a structured failure.

## Lossless round-trip

Unchanged Part payloads pass through byte-for-byte. `[Content_Types].xml` and
package relationship XML retain their original bytes when their semantic models
are unchanged. Dirty or intentionally mutated data is serialized from the
current model.

Unknown Parts, relationships, attributes, namespaces, and extension content
must remain visible and preservable even when no generated type understands
them.

### OPC package signatures and VBA parts

The package layer checks the saved relationship graph before rewriting a file.
If an OPC signature origin links to a signature, the rewrite returns
`PackageError::SignedPackage`. Fluent returns `SaveError::SignedPackage` and the
C ABI returns `OPENXML_E_UNSUPPORTED` with a signature-specific error message.
This covers saves with pending edits, streamed part replacements, and `SaveAs`.
A clean same-path package save can use the byte-preserving no-op path. Use an
external signature verifier to check cryptographic validity.

Metadata edits in DOCM, XLSM, and PPTM preserve existing VBA parts as opaque
payloads, together with their content type and relationship.

## Part import

`OpenXmlPackage::GetUniquePartUri` checks both physical ZIP entries and registered
Parts/content-type overrides. Generated Add methods, imports and Fluent image
and attachment allocation use this common collision check, including after a
save has closed the ZIP handle. Unreferenced source entries still reserve their
names. Explicit low-level same-URI replacement remains a separate operation.

`OpenXmlPartContainer::ImportPart` is the canonical runtime operation.
Cross-package use copies the source Part payload, content type, and relationship
type into a unique destination URI. Same-package use creates a graph-safe clone.
Requested relationship IDs are preserved when available and rejected before
mutation when they conflict.

The operation is non-virtual and implemented once on the hand-written Part
container. It does not add clone/import methods to every generated Part class.

## ABI and distribution

### Embedded attachments

Fluent creates OLE Package attachments without Office. Windows uses structured
storage. Other platforms write MS-CFB v3 files smaller than 2 GiB and use PNG
icons. OLE creation failure returns `IoError`.
Raw attachment bytes must never be labeled as a compound file. Metadata containing
embedded NUL characters is rejected as `InvalidAdd`; oversized Ole10Native fields
return `ResourceLimitExceeded`. Icon fallback uses PNG bytes, a `.png` URI, and
`image/png` together; successful native icons use EMF consistently. Existing
attachment parts can still pass through on any platform.

See `tests/robustness/README.md` for the
bounded mutation and sanitizer harness and its explicit coverage limits.

### Supported distribution lanes

The stable interoperability lane is the C ABI. The C++ API is supported for the
documented compiler/runtime lane and may evolve before a formal stable release.
New hand-written APIs should avoid unnecessary vtable changes, while generated
DOM exports follow the member-level SDK-in-a-DLL policy documented in
`architecture.md`.

Office and LibreOffice interoperability automation is useful release evidence,
but it is not a dependency or core runtime responsibility of the SDK.

### Save failure and compatibility evidence

Each save attempt owns a unique temporary file in the destination directory.
Failure removes that attempt's temporary file, leaves the last committed file
intact and retains dirty Parts for retry. Reads reopen the original source after
a failed attempt. This is a file commit guarantee, not an in-memory rollback of
the caller's edits. Core property edits participate in the same Part write set
and stay pending when a later Part fails to save. Call `Save()` explicitly when
the result matters; destructor cleanup cannot report a commit failure.

An editing session checks the source version captured at open or at its most
recent successful save. Package budget violations still report the resource
limit. A stale session within budget returns `PackageError::SaveTargetChanged`
on save and retry. Fluent returns the corresponding `SaveError`, and
the C ABI returns `OPENXML_E_CONFLICT`. Reopen the latest version before
reapplying changes. SDK writers on Windows and POSIX serialize the final
version check and replacement within the destination directory. Coordinate
same-path saves explicitly when other applications also write that file.

On Windows, transient access/sharing/locking errors during atomic replacement
are retried with a total backoff of at most 150 ms. Persistent failure remains
observable. Seekable ZIP writers finalize local CRC/size fields; raw copies also
normalize descriptor framing while retaining compressed payload bytes. Flat OPC
export includes physical entries even when they have not been materialized as
Part objects, so conversion does not depend on cache state.

The independent document corpus (`tests/compatibility/README.md`) exercises
DOCX/XLSX/PPTX through the C ABI, including repeated edits and unknown Part
preservation. Its optional PDF gate records page/text and same-renderer pixel
comparisons. The fixture provenance and local release sequence are documented
there; passing this small corpus does not imply complete Office compatibility.

## Target Contract Evolution (v4.x)

The ratified v4.x architecture strengthens these foundations inside the private C++23 core (see [architecture-decisions.md](architecture-decisions.md)):

- **Per-Part 4-state mutex (ADR-004)**: each Part URI lives strictly in `RawCompressed`, `RawBytes`, `L0CompactDom`, or `L1DirectIR` (no dual mutable sources); `write_part_xml` fences hot Parts by promoting savepoint baselines and invalidating dependent caches.
- **Exception-free & pre-allocated rollback (ADR-005 / ADR-006)**: `-fno-exceptions -fno-rtti`, WAL-before-mutate Delta-Undo for `noexcept` rollback, `Ready → Editing → Restoring / Pending / Publishing` state machine, and explicit `NOT_PUBLISHED / PUBLISHED / OUTCOME_UNCERTAIN` file publish receipts.
- **MVCC & resource accounting (ADR-008)**: `EnvControlBlock` tracks 7 memory budgets, prevents premature DLL unload (`OPENXML_ERR_ENV_BUSY`), and bounds pinned views (`OPENXML_ERR_VIEW_PIN_BUDGET_EXCEEDED`).
- **Untrusted input hardening (ADR-009)**: reject duplicate normalized ZIP entries and overlapping archives, default `100:1` inflation cap, iterative explicit-stack XML Pull (zero recursion, default depth 256), and linear-time regex polled against `openxml_cancel_t`.
