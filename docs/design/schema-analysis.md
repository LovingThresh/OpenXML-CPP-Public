# OOXML Schema and Code Generation

**[English](schema-analysis.md) | [简体中文](schema-analysis.zh-CN.md)**

## Purpose

OpenXML-CPP generates strongly typed C++ DOM classes from the OOXML schema
model. Generation keeps repetitive schema surface out of hand-written code
while preserving one implementation of core ownership, serialization,
validation, and package behavior.

## Generated module set

The complete typed distribution contains 23 schema modules:

```text
packaging, wordprocessing, spreadsheet, presentation, drawing, math, vml,
office, office2010, office2013, office2016, office2019, office2021,
extendedProperties, customProperties, variantTypes, bibliography, inkML, eMMA,
customXmlDataProperties, customXmlSchemaReferences,
additionalCharacteristics, enums
```

Validation is a hand-written subsystem and is not counted as a schema module.

## Element mapping

Schema elements map to generated C++ classes derived from the hand-written DOM
bases:

- Composite elements own ordered child elements.
- Leaf elements cannot own children.
- Leaf-text elements own escaped character content.
- Unknown elements preserve custom namespaces, attributes, direct text, and
  child content.
- Misc nodes preserve comments, processing instructions, CDATA, and significant
  whitespace.

Generated classes provide typed constructors, attributes, child accessors,
metadata lookup, cloning, parsing, and serialization hooks. Common ownership,
parenting, dirty tracking, namespace preservation, and package integration stay
in the core base classes.

## Metadata

Element metadata records schema identity, availability version, attributes,
particle constraints, and semantic markers. Runtime tables use compact
namespace/name IDs, sorted records, and shared string pools to avoid repeating
large schema strings in the DLL.

Validation queries metadata by stable IDs and target file-format version.
Versioned attributes, particles, and Part constraints are selected at runtime
rather than duplicated as hand-written rules.

## Code generation rules

- Generated output is reproducible from the checked-in schema inputs and
  generator.
- Hand-written behavior belongs in core bases or generator templates, not in
  manual edits to generated files.
- Identity getters with trivial constant bodies remain inline.
- Consumer-linked constructors, typed accessors, metadata, clone, and protected
  XML hooks receive member-level export annotations in SDK-in-a-DLL mode.
- Internal virtuals, static string data, and implementation-only helpers are
  not exported individually.

## DLL boundary

Class-level `dllexport` would exceed the MSVC import-library object limit.
Member-level selection covers the 23-module DOM inside the private kernel object graph,
below MSVC's limit of 65,535. `OPENXML_EXPORT_GENERATED_MODULES` can intentionally
produce a smaller distribution but defaults to the full module set.

The obsolete `/NOIMPLIB` plus `llvm-dlltool` experiment is not part of the
supported build. Import libraries are produced by the normal MSVC link path.

## Extension rules

When adding or changing schema support:

1. Update schema inputs or generator logic.
2. Regenerate all affected headers and sources.
3. Add metadata and round-trip coverage.
4. Validate static and shared-library consumers.
5. Confirm the SDK-in-a-DLL export count remains below the platform limit.

## v4.x Acyclic Split and Table-Driven Evolution (ADR-002)

Audit of `3f31b08` across 153 schemas showed 3,168 cross-module references forming a 14-module SCC in generated sources (headers themselves are already acyclic). The cycles originate from 296 parent files (3,138 child accessor definitions), 134 redundant `#include`s, 601 destructor edges (505 tied to accessors), and 166 enum conversions.

- **Acyclic domain split (verified)**: Dropped the 134 redundant includes, sank 166 enum conversions into `l0_schema_enums`, lifted the 3,138 accessors into domain-sliced targets (`l0_acc_{shared,word,sheet,deck}`), resolved the remaining 96 destructor edges on non-Unity objects, and eliminated `RESCAN`, `WHOLEARCHIVE`, and `DllMain` registration. Verified acyclic across full 3-domain (`51` targets, `4,685` objects, `165` edges) and `word`-only (`32` targets, `3,137` objects `-33.0%`, gzip `-37.2%`). L0 stays strictly private inside `OpenXML::C` — no public `openxml_schema.dll` is split out.
- **v6.0**: Replace the 4,502 generated DOM source pairs with `≤2.5 MB` `.rodata` schema tables and 32-byte `CompactXmlNode` arenas. See [architecture-decisions.md](architecture-decisions.md#adr-002).
