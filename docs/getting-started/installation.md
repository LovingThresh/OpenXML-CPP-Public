# Installation & Build

**[English](installation.md) | [简体中文](installation.zh-CN.md)**

## CMake Targets

OpenXML-CPP exposes a single isolated ABI boundary with optional wrappers and protocol adapter:

| CMake Target | Artifact | Description |
| --- | --- | --- |
| `OpenXML::C` | `openxml.dll` / `libopenxml.so` / `libopenxml.dylib` / `libopenxml.a` | Pure C ABI (`include/openxml/c/*.h`), zero JSON |
| `OpenXML::Fluent` | Interface (header-only) | C++23 wrappers over `OpenXML::C` (`include/openxml/fluent/`) |
| `OpenXML::Protocol` | Static library (optional, `-DOPENXML_BUILD_PROTOCOL=ON`) | JSON / CBOR / MessagePack codec |
| `OpenXML::ProtocolC` | Shared library (optional, shared builds with protocol enabled) | C wrapper over `OpenXML::Protocol` |

## Dependencies

Managed via [`vcpkg.json`](../../vcpkg.json): `pugixml`, `expat`, and `zlib`.

## Building from Source

### 1. Generate Schema Sources

```bash
cd tools
python -m codegen --data-dir ../data --output-dir ../generated
cd ..
```

### 2. Configure, Build, and Test

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

On Windows with MSVC, initialize the x64 developer environment (`vcvars64.bat`) before invoking CMake and Ninja.

For cross-compilation (WebAssembly, Arm64, LoongArch64), see [tools/README.md](../../tools/README.md).

## Consuming via CMake

```cmake
find_package(OpenXML CONFIG REQUIRED)

target_link_libraries(my_c_app PRIVATE OpenXML::C)
target_link_libraries(my_cpp_app PRIVATE OpenXML::Fluent)
# When built with -DOPENXML_BUILD_PROTOCOL=ON:
target_link_libraries(my_proto_app PRIVATE OpenXML::Protocol)
```
