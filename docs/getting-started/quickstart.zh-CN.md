# 快速开始

**[English](quickstart.md) | [简体中文](quickstart.zh-CN.md)**

完成构建与安装后（见[安装与构建](installation.zh-CN.md)），可按宿主语言选择对应入口：

- **C++23 Fluent（最小起点）**：[`samples/01_hello_word.cpp`](../../samples/01_hello_word.cpp)
- **C++23 事务、MVCC 与差异验证**：[`samples/04_transactions_and_rollback.cpp`](../../samples/04_transactions_and_rollback.cpp)、[`samples/05_mvcc_views_and_borrows.cpp`](../../samples/05_mvcc_views_and_borrows.cpp)、[`samples/06_differential_validation.cpp`](../../samples/06_differential_validation.cpp)
- **C++23 Word / Excel / PowerPoint**：[`samples/08_word_tables_styles_and_math.cpp`](../../samples/08_word_tables_styles_and_math.cpp)、[`samples/10_excel_cells_and_formulas.cpp`](../../samples/10_excel_cells_and_formulas.cpp)、[`samples/13_deck_slides_and_shapes.cpp`](../../samples/13_deck_slides_and_shapes.cpp)
- **C++23 异常便利层 / Live Session**：[`samples/16_throwing_and_live_session.cpp`](../../samples/16_throwing_and_live_session.cpp)
- **嵌入式 / 无异常 C++23**：[`samples/17_embedded_noexcept_budgets.cpp`](../../samples/17_embedded_noexcept_budgets.cpp)
- **C11 / 纯 C ABI**：[`samples/18_c11_pure_abi.c`](../../samples/18_c11_pure_abi.c)
- **完整 18 步渐进路径**：[`samples/README.md`](../../samples/README.md)
- **Python**：[`bindings/python/README.md`](../../bindings/python/README.md)
- **Rust**：[`bindings/rust/README.md`](../../bindings/rust/README.md)
- **TypeScript / WebAssembly**：[`bindings/ts_wasm/README.md`](../../bindings/ts_wasm/README.md)

基于安装前缀构建并运行独立 C/C++ 样例：

```bash
cmake --install build-release --prefix install-prefix
cmake -S samples -B build-samples -G Ninja -DCMAKE_PREFIX_PATH="$PWD/install-prefix"
cmake --build build-samples
ctest --test-dir build-samples --output-on-failure
```
