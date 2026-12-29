# OpenXML-CPP Design and Architecture

**[English](index.md) | [简体中文](index.zh-CN.md)**

This directory contains long-lived, normative design documents for OpenXML-CPP.

## Core documents

| Document | Responsibility |
| --- | --- |
| [vision.md](vision.md) | Product vision, design principles, and distribution model |
| [architecture.md](architecture.md) | Single-boundary architecture, root isolation, and module ownership |
| [architecture-decisions.md](architecture-decisions.md) | Architecture decision records (`ADR-001` – `ADR-012`) |
| [c-abi-idl-spec.md](c-abi-idl-spec.md) | Single-source IDL (`spec/openxml_v4.idl.yaml`) and cross-arch layout |
| [kernel-runtime.md](kernel-runtime.md) | Kernel runtime contracts (handles, budgets, Flat OPC, `ReadView`, transactions) |
| [../architecture/staged-publication.md](../architecture/staged-publication.md) | Staged candidate preview, file/stream publish outcomes, and idempotency scope |
| [sdk-contracts.md](sdk-contracts.md) | Validation, streaming, package mutation, round-trip, and error contracts |
| [schema-analysis.md](schema-analysis.md) | Schema generation model and acyclic domain splitting |

## Supporting documents

- [Installation & Build](../getting-started/installation.md)
- [Troubleshooting](../troubleshooting.md)
