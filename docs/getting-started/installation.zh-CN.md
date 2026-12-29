# 安装与构建

**[English](installation.md) | [简体中文](installation.zh-CN.md)**

## CMake 目标

OpenXML-CPP 提供单一隔离的 ABI 边界，以及纯头文件封装与可选协议适配层：

| CMake 目标 | 产物 | 说明 |
| --- | --- | --- |
| `OpenXML::C` | `openxml.dll` / `libopenxml.so` / `libopenxml.dylib` / `libopenxml.a` | 纯 C ABI（`include/openxml/c/*.h`），内核零 JSON |
| `OpenXML::Fluent` | Interface（纯头文件） | 基于 `OpenXML::C` 的 C++23 封装（`include/openxml/fluent/`） |
| `OpenXML::Protocol` | 静态库（可选，`-DOPENXML_BUILD_PROTOCOL=ON`） | JSON / CBOR / MessagePack 协议编解码器 |
| `OpenXML::ProtocolC` | 动态库（可选，动态构建且开启协议时） | `OpenXML::Protocol` 的纯 C 封装 |

## 依赖

由 [`vcpkg.json`](../../vcpkg.json) 管理：`pugixml`、`expat`、`zlib`。

## 从源码构建

### 1. 生成 Schema 源码

```bash
cd tools
python -m codegen --data-dir ../data --output-dir ../generated
cd ..
```

### 2. 配置、构建与测试

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

在 Windows MSVC 环境下，执行 CMake 与 Ninja 前请先加载 x64 开发环境（`vcvars64.bat`）。

WebAssembly / Arm64 / LoongArch64 交叉编译见 [tools/README.md](../../tools/README.md)。

## CMake 接入

```cmake
find_package(OpenXML CONFIG REQUIRED)

target_link_libraries(my_c_app PRIVATE OpenXML::C)
target_link_libraries(my_cpp_app PRIVATE OpenXML::Fluent)
# 若构建时开启了 -DOPENXML_BUILD_PROTOCOL=ON：
target_link_libraries(my_proto_app PRIVATE OpenXML::Protocol)
```
