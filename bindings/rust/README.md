# OpenXML-CPP Rust SDK (`openxml` & `openxml-sys`)

Official Cargo workspace providing zero-dependency C ABI v4 bindings and safe
RAII wrappers for `OpenXML-CPP` (`OpenXML::C`).

## Crates

- **`openxml-sys`** (`bindings/rust/openxml-sys/`): raw FFI declarations
  generated directly from `spec/openxml_v4.idl.yaml` (`src/generated.rs`) with
  compile-time `size_of`, `align_of`, and `offset_of!` assertions covering all
  297 ABI records (including 32-bit pointer-slot padding).
- **`openxml`** (`bindings/rust/openxml/`): idiomatic safe Rust SDK built on
  `openxml-sys` with zero crates.io runtime dependencies:
  - Deterministic `Drop` cleanup for every handle.
  - Structured `Result<T, Error>` decoding (`ErrorCode`, `ErrorCategory`,
    `ErrorPhase`, `retryable`, `op_id`, `path`) with immediate release of
    underlying `openxml_error_t*` handles.
  - Lifetime-bound borrowed views over `BlobLease`, `QueryResult`, and
    streaming cursor rows/pages/paragraphs.
  - Explicit per-handle `Send` / `Sync` contracts (see below).
- Existing standalone helpers remain intact:
  - `bindings/rust/ops.rs`: generated operation ID constants.
  - `bindings/rust/omml_builder.rs`: standalone zero-dependency OMML builder.

## Per-Handle `Send` / `Sync` Contract

| Handle | `Send` | `Sync` | Mechanism |
| --- | :---: | :---: | --- |
| `Environment` | Yes | Yes | Atomic refcount, atomic recording flag, bucket-locked registry |
| `Document` | Yes | Yes | Per-document mutex (`gate`) + immutable MVCC root snapshots |
| `ReadView` | Yes | Yes | Immutable snapshot + reader-lane synchronized pinning |
| `BlobLease` | Yes | Yes | Immutable byte buffer released strictly on `Drop` |
| `QueryResult` | Yes | Yes | Immutable result arena released strictly on `Drop` |
| `CancelToken` | Yes | Yes | Atomic cancellation flag + registry pinning |
| `LiveSession` | Yes | Yes | Session mutex (`gate`) + lock-free callback dispatch |
| `Error` | Yes | Yes | Owned decoded struct (`'static`) |
| `Transaction` | Yes | No | Exclusive writer state (`PhantomData<Cell<()>>`) |
| `Stage` | Yes | No | Exclusive staged candidate (`PhantomData<Cell<()>>`) |
| `SheetStreamWriter` | Yes | No | Exclusive streaming output cursor |
| `SheetStreamReader` | Yes | No | Exclusive streaming input cursor borrowing `&mut self` |
| `SlideReader` | Yes | No | Exclusive streaming input cursor borrowing `&mut self` |
| `WordStoryReader` | Yes | No | Exclusive streaming input cursor borrowing `&mut self` |

## Build Configuration (`openxml-sys`)

Set one of the following environment variables so `openxml-sys/build.rs` can
locate `libopenxml.{so,dylib,a}` or `openxml.{dll,lib}`:

- `OPENXML_LIB_DIR`: directory containing the built library.
- `OPENXML_INSTALL_PREFIX`: CMake install prefix (`lib/`, `lib64/`, or `bin/`).
- `OPENXML_STATIC=1` (or `OPENXML_LINK_MODE=static`): link `libopenxml.a`
  statically.
- `OPENXML_STATIC_EXTRA_LIBS`: comma-separated override for static transitive
  dependencies (defaults on Linux to `stdc++,pugixml,expat,z`).
- `OPENXML_RPATH=1`: embed `-Wl,-rpath,<OPENXML_LIB_DIR>` when linking
  dynamically on Linux/macOS.

## Quick Verification

```sh
# Dynamic link test suite + compile_fail doctests
OPENXML_LIB_DIR=/path/to/build/engine \
LD_LIBRARY_PATH=/path/to/build/engine \
cargo test --manifest-path bindings/rust/Cargo.toml

# Formatting and lints
cargo fmt --manifest-path bindings/rust/Cargo.toml --all -- --check
OPENXML_LIB_DIR=/path/to/build/engine \
cargo clippy --manifest-path bindings/rust/Cargo.toml --all-targets -- -D warnings

# Standalone legacy OMML builder tests
rustc --test bindings/rust/omml_builder.rs -o /tmp/test_omml_builder && /tmp/test_omml_builder

# Cross-language ThreadSanitizer proof (zero suppressions, with Clang TSan static libopenxml.a)
rustup component add rust-src
OPENXML_LIB_DIR=/path/to/tsan-build/engine \
OPENXML_STATIC=1 \
RUSTC_BOOTSTRAP=1 \
RUSTFLAGS="-Z sanitizer=thread" \
TSAN_OPTIONS="halt_on_error=1:second_deadlock_stack=1" \
cargo test -Z build-std --manifest-path bindings/rust/Cargo.toml \
  --target x86_64-unknown-linux-gnu --tests
```

## License

Dual-licensed under `AGPL-3.0-or-later` or a commercial license. See
`LICENSE` in each crate and the repository root.
