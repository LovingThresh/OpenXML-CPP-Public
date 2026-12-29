# Troubleshooting

**[English](troubleshooting.md) | [简体中文](troubleshooting.zh-CN.md)**

## Schema Sources Missing

If CMake fails with `Regenerate the schema with python -m codegen`, generate build inputs from `data/` first:

```bash
cd tools
python -m codegen --data-dir ../data --output-dir ../generated
cd ..
```

## MSVC Developer Environment (Windows)

Before running CMake, Ninja, or CTest with MSVC, initialize the x64 developer environment (`vcvars64.bat`) so `INCLUDE` and `LIB` are non-empty. Missing standard headers such as `<cstddef>` or `<cstring>` usually indicate the environment was not initialized.

Do not mix CMake, Ninja, vcpkg, or MSVC toolset versions inside the same build directory.

## Dependency Discovery

Dependencies are declared in [`vcpkg.json`](../vcpkg.json): `pugixml`, `expat`, and `zlib`. Make sure `VCPKG_ROOT` (or `-DCMAKE_TOOLCHAIN_FILE`) points to your vcpkg checkout and matches your target triplet.

## Runtime Shared Library Not Found

When running tests or standalone executables against a shared build:

- **Windows**: prepend `<build-dir>/engine` (and `<build-dir>/vcpkg_installed/<triplet>/bin` if using dynamic vcpkg) to `PATH`.
- **Linux / macOS**: ensure `libopenxml.so` / `libopenxml.dylib` is on `LD_LIBRARY_PATH` / `DYLD_LIBRARY_PATH` or linked with `$ORIGIN` / `@loader_path` rpath.

## Incremental Builds After Header Changes

With non-English MSVC locales, `/showIncludes` may occasionally miss stale object files after struct layout or inline-to-TU refactors. Delete only the affected non-schema `.obj` files rather than running a full clean (which would rebuild thousands of generated schema objects).

## External CMake Consumers

Consume OpenXML-CPP through an installed package:

```cmake
find_package(OpenXML CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE OpenXML::C)
```

Do not include internal `engine/` headers or generated sources directly.
