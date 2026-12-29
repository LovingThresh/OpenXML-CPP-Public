# OpenXML Native Python Binding (C ABI v4)

Zero-dependency Python 3.10+ bindings over the OpenXML-CPP single-boundary C ABI v4 (`OpenXML::C`).

## Installation & Quickstart

The PyPI distribution name is `openxml-cpp`; the Python import package remains `openxml`:

```bash
pip install openxml-cpp
```

```python
import openxml

print(openxml.__version__)
```

- Regular operations invoke the strongly typed L2 C ABI directly through generated `ctypes.Structure` definitions locked byte-for-byte against `abi_layout_*.json`.
- Optional L3 protocol support (`openxml.protocol`) lazily loads `openxml_protocol_c` when present and is never required for L2 usage.
- Full context-manager RAII lifetimes for `Env`, `NativeDocument`, `Transaction`, `Stage`, `ReadView`, `CancelToken`, `BlobLease`, `LiveSession`, and streaming readers/writers.

## Library Resolution

1. `OPENXML_LIBRARY` (explicit shared library path)
2. `OPENXML_DLL_DIR` (directory containing `openxml.dll` / `libopenxml.so` / `libopenxml.dylib`)
3. Bundled `openxml/_native/` directory (wheels)

Optional protocol library:

1. `OPENXML_PROTOCOL_LIBRARY`
2. `OPENXML_DLL_DIR`
3. Same directory as the loaded core library or `openxml/_native/`

## License

Dual-licensed under GNU AGPL v3.0 (`AGPL-3.0-or-later`) or a Commercial License.
See `LICENSE` in this package and the repository root.
