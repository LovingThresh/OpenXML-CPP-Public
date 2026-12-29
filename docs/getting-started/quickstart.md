# Quickstart

**[English](quickstart.md) | [简体中文](quickstart.zh-CN.md)**

After building and installing OpenXML-CPP (see [Installation](installation.md)), pick the interface that fits your host language:

- **C++23 Fluent (minimal start)**: [`samples/01_hello_word.cpp`](../../samples/01_hello_word.cpp)
- **C++23 Transactions, MVCC & validation**: [`samples/04_transactions_and_rollback.cpp`](../../samples/04_transactions_and_rollback.cpp), [`samples/05_mvcc_views_and_borrows.cpp`](../../samples/05_mvcc_views_and_borrows.cpp), and [`samples/06_differential_validation.cpp`](../../samples/06_differential_validation.cpp)
- **C++23 Word / Excel / PowerPoint**: [`samples/08_word_tables_styles_and_math.cpp`](../../samples/08_word_tables_styles_and_math.cpp), [`samples/10_excel_cells_and_formulas.cpp`](../../samples/10_excel_cells_and_formulas.cpp), and [`samples/13_deck_slides_and_shapes.cpp`](../../samples/13_deck_slides_and_shapes.cpp)
- **C++23 Throwing / Live Session**: [`samples/16_throwing_and_live_session.cpp`](../../samples/16_throwing_and_live_session.cpp)
- **Embedded / no-exception C++23**: [`samples/17_embedded_noexcept_budgets.cpp`](../../samples/17_embedded_noexcept_budgets.cpp)
- **C11 / pure ABI**: [`samples/18_c11_pure_abi.c`](../../samples/18_c11_pure_abi.c)
- **Full 18-step track**: [`samples/README.md`](../../samples/README.md)
- **Python**: see [`bindings/python/README.md`](../../bindings/python/README.md)
- **Rust**: see [`bindings/rust/README.md`](../../bindings/rust/README.md)
- **TypeScript / WebAssembly**: see [`bindings/ts_wasm/README.md`](../../bindings/ts_wasm/README.md)

Build and run the standalone C/C++ samples against an installed prefix:

```bash
cmake --install build-release --prefix install-prefix
cmake -S samples -B build-samples -G Ninja -DCMAKE_PREFIX_PATH="$PWD/install-prefix"
cmake --build build-samples
ctest --test-dir build-samples --output-on-failure
```
