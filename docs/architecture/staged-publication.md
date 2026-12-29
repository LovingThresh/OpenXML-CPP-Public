# v4 Candidate Preview and Staged Publication

**[English](staged-publication.md) | [简体中文](staged-publication.zh-CN.md)**

`openxml_tx_begin` acquires exclusive write ownership. After editing, callers may continue using `openxml_tx_prepare` and `openxml_tx_publish` to publish the in-memory root only. To preview or deliver bytes externally, call `openxml_tx_stage` directly from `Editing`. This path validates the draft and permissions, freezes candidate bytes, and hands back an independent `openxml_stage_t`; the original transaction handle can be released immediately and can no longer mutate or commit.

- Package documents support `ZIP` and `Flat OPC`. Synthetic command-created documents without a package use `SNAPSHOT` (diagnostic XML fragments).
- `openxml_stage_preview` returns a read-only blob lease to candidate bytes (release via `openxml_blob_release`). `openxml_stage_sha256` writes the lowercase hex digest plus NUL terminator into a buffer of at least 65 bytes.
- Ordinary readers keep seeing the prior revision. Releasing an unconfirmed candidate discards the changes. `dry_run=1` restores the prior revision before returning; the candidate is preview-only and does not occupy an idempotency key. Every path must call `openxml_stage_release`.
- Finalization re-checks write permissions and base revision. User callbacks run outside the document lock and may read the prior revision. Concurrent writes and duplicate confirmations are rejected. Existing views retain the prior revision.

| Finalize Entry | Success Condition | Failure & Retry |
| --- | --- | --- |
| `openxml_stage_finalize_memory` | Reserves lease and switches root before handing out buffer | On budget failure, output is null and candidate remains releasable |
| `openxml_stage_finalize_file` | UTF-8 path (null expects new file only; overwrite requires 64-char lowercase hex SHA-256 of existing target). Stages in same directory, re-checks target under cooperative lock, and replaces atomically | Target drift returns conflict. Windows retries transient sharing violations with backoff. Ambiguous replace re-reads target hash; unknown/third content reports `UNCERTAIN` |
| `openxml_stage_finalize_stream` | `write` returns accepted byte count. Optionally pair `commit` and `abort` (`commit` returns `PublishOutcome`) | Short write reports actual bytes and invokes `abort` if provided. Without transactional support after partial writes, reports `UNCERTAIN`. `abort` runs only on explicit `commit` rejection |

`openxml_publish_receipt_t` reports revision, bytes written, publish outcome, and replay flag. For requests with uncertain external effects, retain the prior root and uncertain receipt — verify on the receiving side and never auto-rewrite. Cooperative locks coordinate only processes following the same lock protocol; atomic single-file visibility does not provide cross-process crash-safe idempotency storage.

## Idempotency Scope

The entire key may be omitted. When supplied, principal and client keys each accept 1–255 UTF-8 bytes. Document instance, principal, session epoch, and client key identify a record (at most 1,024 retained per document). Re-submitting the same record checks candidate hash, format, delivery mode, file path, and original target hash: an exact match returns the original receipt and revision without switching roots or invoking write callbacks, while content or destination drift returns conflict. Stream receivers are differentiated by distinct client keys from the caller. Newly opened documents do not inherit records from previous instances. Explicit failures do not occupy the key and allow retry after checking the target.

C declarations are generated from the [IDL](../../spec/openxml_v4.idl.yaml).
[Stream callback examples](../../tests/abi/Editing.cpp) and [three-format publication regressions](../../tests/conformance/publication.py) cover callback re-entrancy, rejection, candidate isolation, duplicate requests, and file races.
