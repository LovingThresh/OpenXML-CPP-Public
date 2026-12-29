# OpenXML-CPP Code Generator Tools

This directory contains the Python-based code generator for OpenXML-CPP.

## Single-boundary cross builds

Run these commands from the repository root on Linux or WSL. Use a Linux
filesystem for the checkout under WSL. Install Git, curl, xz, Ninja, CMake
3.25–3.x, Python 3.10+ and PyYAML. Allow several GB of build space. Set
`CMAKE_BUILD_PARALLEL_LEVEL` to limit concurrency (default 4).

```bash
tools/build_cross.sh wasm32 full
tools/build_cross.sh wasm32 word
```

Run the profiles sequentially. They share downloaded dependencies and the
generated source tree. If `emcmake` is missing the script installs emsdk
3.1.74 under `build/cross/wasm32`. An active SDK takes precedence. CI pins
3.1.74. The script uses the SDK zlib port, static Expat 2.7.3 and pugixml
1.15, and fast_float 8.0.2 for floating-point parsing on this libc++.

Each Release build uses independent schema objects, a shared precompiled
header, a static C library and a single-threaded Node consumer. No pthreads
or shared Wasm memory are required. The C entry points come from the IDL
export manifest. The protocol adapter is a separate consumer. To exercise
the resulting module directly, keep the JS and Wasm files together and run

```bash
node tests/abi/wasm_module.cjs build-wasm32-full/engine/openxml.js
```

The test reads offsets from `tests/abi/generated/abi_layout_wasm32.json`,
edits a DOCX, forces memory growth, copies the saved lease and reopens it.
An optional second argument writes the saved DOCX to a new path. The
module exposes the C ABI and allocator. The Word profile also links
`engine/openxml_word_wasi.wasm`, a single-threaded reactor for the
[TypeScript SDK](../bindings/ts_wasm/README.md). To pack it and run the
installed consumer, WASI, Deno, Chromium Web Worker and workerd tests,
use Node 24 and an installed Chromium or Chrome.

```bash
cd bindings/ts_wasm
python3 -m pip install wasmtime==39.0.0
npm ci --ignore-scripts
npm pack
npm test
python3 -B test/wasi.py
CHROME_BIN=/usr/bin/chromium npm run test:hosts
```

For Linux Arm64 and LoongArch64 use Debian 13 with `binutils`, `qemu-user`,
`g++-aarch64-linux-gnu` and `g++-loongarch64-linux-gnu`. Each build uses
the target compiler for the kernel and its dependencies. Set `CROSS_SYSROOT`
to override the QEMU runtime root (default `/usr/<arch>-linux-gnu`).

```bash
tools/build_cross.sh aarch64
tools/build_cross.sh loongarch64
```

Find JUnit XML, linked images and measurement JSON under
`build-<arch>-<profile>/{regression.xml,engine/,size/}`. Size records refer
to the linked library or Wasm module, excluding test runners and JS glue.
To reproduce the CI summary, collect the JSON files in one directory and
run `python3 tools/track_size.py --dashboard all-sizes/*.json --output sizes.md`.
Missing Linux x64, Arm64, LoongArch64 or either Wasm measurement fails
the dashboard check. The summary also includes any Windows and instrumented
builds present in the directory.

## Overview

The code generator reads JSON schema files from the `data/` directory and generates C++ element classes, enum types, and part classes.

## Directory Structure

```
tools/
├── codegen/               # Code generator package
│   ├── __init__.py       # Package initialization and exports
│   ├── __main__.py       # CLI entry point
│   ├── models.py         # Data models (SchemaType, SchemaAttribute, etc.)
│   ├── loaders.py        # Schema and namespace data loaders
│   ├── element_generator.py  # C++ element class generator
│   ├── child_accessors.py    # Child getters, setters and schema ordering
│   ├── element_extensions.py # Extra includes and inline methods by element
│   ├── enum_generator.py     # C++ enum class generator
│   ├── part_generator.py     # C++ part class generator
│   ├── cmake_generator.py    # CMakeLists.txt generator
│   ├── validation_generator.py # Schema validation metadata generator
│   └── cpp_writer.py         # C++ code writer utility
├── idl_compiler.py        # C ABI IDL compiler
├── audit_boundary.py      # Boundary, kernel flag, and export auditor
├── audit_schema.py        # Schema symbol graph auditor
├── check_policy.py        # Repository static policy gate
├── check_version_sync.py  # Version sync checker against CMakeLists.txt
├── stream_schema.py       # Streaming XML schema table generator
├── build_cross.sh         # Wasm32 / Arm64 / LoongArch64 cross builds
├── wheel/                 # Native Python wheel build and verify scripts
└── README.md              # This file
```

## Usage

Run the code generator from the `tools/` directory:

```bash
cd tools

# Generate all code (elements, enums, parts)
python -m codegen --data-dir ../data --output-dir ../generated

# Generate only element classes
python -m codegen --data-dir ../data --output-dir ../generated --elements

# Generate only enum classes
python -m codegen --data-dir ../data --output-dir ../generated --enums

# Generate only part classes
python -m codegen --data-dir ../data --output-dir ../generated --parts

# Verbose output
python -m codegen --data-dir ../data --output-dir ../generated --verbose

# Dry run (show what would be generated without writing files)
python -m codegen --data-dir ../data --output-dir ../generated --dry-run
```

## Generated Output

The generator produces:

- **Element Classes**: ~4331 C++ classes representing OpenXML elements
  - Location: `generated/gen_include/openxml/{namespace}/{ClassName}.hpp`
  - Location: `generated/gen_src/openxml/{namespace}/{ClassName}.cpp`

- **Enum Classes**: ~581 enum types with Parse/ToString functions
  - Location: `generated/gen_include/openxml/{namespace}/Enums.hpp`
  - Location: `generated/gen_src/openxml/{namespace}/Enums.cpp`

- **Part Classes**: ~125 part classes for document parts
  - Location: `generated/gen_include/openxml/packaging/{PartName}.hpp`
  - Location: `generated/gen_src/openxml/packaging/{PartName}.cpp`

- **CMakeLists.txt**: Build configuration for generated code
  - Location: `generated/CMakeLists.txt`

## Key Features

### Element Generator (`element_generator.py`)

- Generates C++ classes with proper inheritance hierarchy
- Supports composite elements (with children) and leaf elements (text/empty)
- Generates attribute accessors (Get/Set methods)
- Generates child element accessors
- Generates `LoadFromXmlNode()` for XML deserialization (pugixml)
- Generates `GetAttributeNames()` and `GetAttribute()` for XML serialization
- Generates ElementFactory registration for dynamic element creation
- Handles all attribute types (string, int, bool, enum, etc.)

### Enum Generator (`enum_generator.py`)

- Generates C++ enum classes from schema enums
- Generates `Parse{EnumName}()` function for string-to-enum conversion
- Generates `ToString()` function for enum-to-string conversion
- Generates `IsValid{EnumName}()` for validation

### Part Generator (`part_generator.py`)

- Generates C++ part classes for document parts
- Supports typed root element access
- Generates part relationships handling

## Schema Data

The generator requires schema data in JSON format from the Open-XML-SDK:

```bash
# Get schema data from Open-XML-SDK
git clone https://github.com/OfficeDev/Open-XML-SDK.git temp-sdk
cp -r temp-sdk/gen/DocumentFormat.OpenXml/src/GeneratedCode/data/* data/
rm -rf temp-sdk
```

## Requirements

- Python 3.10+
- No external Python packages required

## Architecture

```
JSON Schema Files (data/)
         │
         ▼
┌─────────────────────┐
│   GeneratorContext  │ ◄─── Loads and caches all schema data
│   (loaders.py)      │
└─────────────────────┘
         │
         ▼
┌─────────────────────┐
│ ElementGenerator    │ ◄─── Generates C++ element classes
│ EnumGenerator       │ ◄─── Generates C++ enum classes
│ PartGenerator       │ ◄─── Generates C++ part classes
│ CMakeGenerator      │ ◄─── Generates CMakeLists.txt
└─────────────────────┘
         │
         ▼
Generated C++ Code (generated/)
```

## Extending

To add support for new element features:

1. Update `models.py` if new schema fields are needed
2. Update `element_generator.py` to generate the new code
3. Run the generator to regenerate all classes

## Notes

- Generated files should not be committed to the repository
- Regenerate after schema updates or generator changes
- The generator is idempotent - running it multiple times produces the same output
