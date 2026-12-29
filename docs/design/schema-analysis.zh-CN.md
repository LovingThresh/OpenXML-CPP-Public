# OOXML Schema 与代码生成

**[English](schema-analysis.md) | [简体中文](schema-analysis.zh-CN.md)**

## 目的

OpenXML-CPP 从 OOXML schema 模型生成强类型 C++ DOM。重复 schema 表面由生成器
维护，所有权、序列化、Validation 与 Package 行为仍由手写核心统一实现。

## Generated modules

完整 typed distribution 包含 23 个 schema modules：

~~~text
packaging, wordprocessing, spreadsheet, presentation, drawing, math, vml,
office, office2010, office2013, office2016, office2019, office2021,
extendedProperties, customProperties, variantTypes, bibliography, inkML, eMMA,
customXmlDataProperties, customXmlSchemaReferences,
additionalCharacteristics, enums
~~~

Validation 是手写 subsystem，不计入 schema module。

## Element 映射

- Composite element 持有有序 children。
- Leaf element 不能持有 child。
- Leaf-text element 持有转义后的字符内容。
- Unknown element 保留自定义 namespace、attribute、direct text 和 child content。
- Misc node 保留 comment、processing instruction、CDATA 与 significant whitespace。

Generated class 提供 typed constructor、attribute、child accessor、metadata lookup、
clone、parse 与 serialization hook。parenting、dirty tracking、namespace preservation
和 package integration 位于核心基类。

## Metadata

Element metadata 记录 schema identity、availability version、attribute、particle
constraint 与 semantic marker。运行时使用 namespace/name ID、排序记录和共享字符串
池，避免在 DLL 中重复 schema string。版本化 attribute、particle 与 Part constraint
在运行时按目标版本选择。

## 生成与 DLL 规则

- 输出必须可以由 checked-in schema input 和 generator 复现。
- 手写行为进入 core base 或 generator template，不直接修改 generated file。
- 简单 identity getter 保持 inline。
- constructor、typed accessor、metadata、clone 与 protected XML hook 使用
  member-level export。
- internal virtual、static string data 与 implementation helper 不逐项导出。

Class-level <code>dllexport</code> 会超过 MSVC import-library object 上限。此前完整
23-module SDK-in-a-DLL 导出约 `63,468 / 65,535` 个符号。<code>/NOIMPLIB</code> 与
<code>llvm-dlltool</code> 不属于支持构建。

## 扩展流程

1. 修改 schema input 或 generator。
2. 重新生成全部受影响 header 和 source。
3. 增加 metadata 与 round-trip coverage。
4. 验证 static 与 shared consumers。
5. 确认 SDK-in-a-DLL export count 仍低于平台上限。

## v4.x 按域解环与表驱动演进（ADR-002）

基于 `3f31b08` 对 153 份 Schema 的实证审计：生成头文件本身已无环，3,168 条跨模块引用形成的 14 模块强连通分量全部源自 296 个父类的 3,138 个子访问器方法体、134 个冗余 `#include`、601 处析构依赖（其中 505 处属于子项访问器）与 166 处枚举转换。

- **按域无环切片（已验证）**：已清理 134 冗余 `#include`，将 166 处枚举转换下沉至 `l0_schema_enums`，将 3,138 个子访问器按域切片上移至 `l0_acc_{shared,word,sheet,deck}`，逐项清零残余 96 处析构边，移除 `RESCAN` / `WHOLEARCHIVE` / `DllMain` 装配锁。三域全量（`51` 目标 / `4,685` 对象 / `165` 边）与单域 `word`-only（`32` 目标 / `3,137` 对象 `-33.0%` / gzip `-37.2%`）均严格无环。L0 保持 100% 私有静态聚合，不拆公有 `openxml_schema.dll`。
- **v6.0**：用 `≤2.5 MB` `.rodata` 元数据表 + 32 字节 `CompactXmlNode` 替代全部 4,502 对生成 DOM 源文件。详见 [architecture-decisions.zh-CN.md](architecture-decisions.zh-CN.md#adr-002)。
