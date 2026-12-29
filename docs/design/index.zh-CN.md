# OpenXML-CPP 设计与架构

**[English](index.md) | [简体中文](index.zh-CN.md)**

本目录保留 OpenXML-CPP 长期有效的规范性设计文档。

## 核心文档

| 文档 | 职责 |
| --- | --- |
| [vision.zh-CN.md](vision.zh-CN.md) | 产品愿景、设计原则与分发形态 |
| [architecture.zh-CN.md](architecture.zh-CN.md) | 单边界架构、编译根隔离与模块归属 |
| [architecture-decisions.zh-CN.md](architecture-decisions.zh-CN.md) | 核心架构决策记录（`ADR-001` ~ `ADR-012`） |
| [c-abi-idl-spec.zh-CN.md](c-abi-idl-spec.zh-CN.md) | 单一 IDL（`spec/openxml_v4.idl.yaml`）与跨架构布局 |
| [kernel-runtime.zh-CN.md](kernel-runtime.zh-CN.md) | 内核运行时契约（句柄、预算、Flat OPC、`ReadView`、事务） |
| [../architecture/staged-publication.zh-CN.md](../architecture/staged-publication.zh-CN.md) | 候选预览、分阶段文件/流发布与幂等作用域 |
| [sdk-contracts.zh-CN.md](sdk-contracts.zh-CN.md) | 校验、流式读写、包修改、round-trip 与错误契约 |
| [schema-analysis.zh-CN.md](schema-analysis.zh-CN.md) | Schema 生成模型与按域解环 |

## 支持文档

- [安装与构建](../getting-started/installation.zh-CN.md)
- [常见问题排查](../troubleshooting.zh-CN.md)
