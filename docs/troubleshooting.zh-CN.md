# 常见问题排查

**[English](troubleshooting.md) | [简体中文](troubleshooting.zh-CN.md)**

## 缺少 Schema 生成源码

若 CMake 报错 `Regenerate the schema with python -m codegen`，请先从 `data/` 生成构建输入：

```bash
cd tools
python -m codegen --data-dir ../data --output-dir ../generated
cd ..
```

## MSVC 开发环境未初始化（Windows）

在 Windows 上使用 MSVC 执行 CMake、Ninja 或 CTest 前，须先初始化 x64 开发环境（`vcvars64.bat`），确保 `INCLUDE` 与 `LIB` 非空。出现 `<cstddef>`、`<cstring>` 等标准头缺失通常是未初始化环境导致的。

不要在同一个构建目录中混用不同的 CMake、Ninja、vcpkg 或 MSVC 工具链版本。

## 依赖查找失败

依赖项定义在 [`vcpkg.json`](../vcpkg.json)：`pugixml`、`expat`、`zlib`。请确认 `VCPKG_ROOT`（或 `-DCMAKE_TOOLCHAIN_FILE`）指向有效的 vcpkg 目录且与目标 triplet 一致。

## 运行时找不到动态库

在动态库构建下运行测试或独立程序时：

- **Windows**：将 `<build-dir>/engine`（若使用动态 vcpkg，连同 `<build-dir>/vcpkg_installed/<triplet>/bin`）置于 `PATH` 最前。
- **Linux / macOS**：确保 `libopenxml.so` / `libopenxml.dylib` 位于 `LD_LIBRARY_PATH` / `DYLD_LIBRARY_PATH`，或已配置 `$ORIGIN` / `@loader_path` rpath。

## 修改头文件后的增量编译异常

中文等非英文区域设置的 MSVC 下，`/showIncludes` 偶发漏编结构体布局变化或内联迁移后的旧 `.obj`。仅定向删除受影响的非 Schema `.obj` 文件即可，避免执行全量 clean 重编数千个生成目标。

## 外部 CMake 接入

外部项目应通过安装后的包接入：

```cmake
find_package(OpenXML CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE OpenXML::C)
```

不要直接包含 `engine/` 内部头文件或生成源码。
