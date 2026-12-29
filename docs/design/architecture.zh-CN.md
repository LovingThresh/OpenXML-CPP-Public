# OpenXML-CPP 架构规范（v4.x）

**[English](architecture.md) | [简体中文](architecture.zh-CN.md)**

> **实现状态**：单边界架构引擎（`201` 项 IDL 操作、`126` 个纯 C 导出、Header-Only C++23 `OpenXML::Fluent`、Python / Rust / TypeScript-Wasm 绑定与可选 `OpenXML::Protocol`）。配套 [architecture-decisions.zh-CN.md](architecture-decisions.zh-CN.md)（`ADR-001` ~ `ADR-012`）、[c-abi-idl-spec.zh-CN.md](c-abi-idl-spec.zh-CN.md) 与 `spec/openxml_v4.idl.yaml`。

---

## 1. 定位与边界（Role & Boundaries）

**OpenXML-CPP** 是独立、跨平台、工业级的原生 OOXML 文档核心引擎。它负责 OPC 打包与 Flat OPC 容器处理、非信任文档纵深安全解析、结构化读写与领域编辑、公式求值、流式增量处理、固定版本并发只读视图、ECMA-376 差量校验、事务原子回滚以及字节级无损往返保存。

它**完全不依赖** Microsoft Office、COM、VSTO、Office.js、WPS 或 .NET Open XML SDK，可在桌面、服务端、移动端、信创平台（Arm64 / LoongArch64）、浏览器 WebAssembly 及 WASI/边缘无服务器沙盒中独立运行。

### 严格的职责边界

| 属于 OpenXML-CPP 核心引擎                                    | 属于外部应用与独立生态项目（严禁侵入内核）                   |
| ------------------------------------------------------------ | ------------------------------------------------------------ |
| OPC ZIP / Flat OPC XML 读写、压缩流直通、关系与内容类型维护  | 图形界面、编辑器交互、用户授权与多租户业务工作流             |
| 非信任文档安全防护（防 ZIP 炸弹/重复条目/XXE/爆栈/ReDoS）    | 排版引擎与光栅化/PDF 绘制（由外部渲染引擎承担）            |
| Word / Excel / PowerPoint 全量强类型编辑、OMML AST、公式与流式读写 | Office.js / WPS / UNO / ONLYOFFICE 宿主交互与保存时机（由 **OpenXML Live** 承担） |
| 样式 7 级继承链与主题色预解析、依赖闭包 `ChangeSet`、固定版本 MVCC 读视图 | 面向终端产品的文档比对工作流、翻译编排、审阅 UI（由 **OpenXML-Workbench** / **DocGraph** 等外部应用承担） |
| 事务与嵌套保存点、无损往返、分阶段发布、多端统一纯 C 二进制契约 | 特定大模型的 Prompt 编排、IM 机器人消息网关与云端任务队列    |

> Office / WPS 等桌面或 Web 套件可以是外部宿主壳，但**永远不是核心引擎的运行时或编译期依赖**。

---

## 2. 总体拓扑与依赖方向（System Topology）

OpenXML-CPP 采用 **“私有 C++23 无异常核心引擎 → 唯一稳定二进制防火墙（`OpenXML::C` v4.x）→ 平行多端消费薄壳”** 的扁平单防火墙架构。依赖方向严格单向向下，严禁任何跨层回环或绕过防火墙直连私有内核。

```text
+===================================================================================+
|                     外部消费生态与平行薄壳（零私有头文件可见）                        |
|                                                                                   |
|  [OpenXML::Fluent]     [OpenXML::Protocol (可选 L3)]    [多语言原生 SDK & CLI]      |
|  Header-Only C++23     JSON / CBOR / MsgPack / MCP     Py / Rust / TS-Wasm / C#   |
|  (Workbench/DocGraph)  (AI Agent / 声明式 RPC)          Go / Java / Swift / ArkTS  |
|                                                                                   |
|  [外部渲染消费方]        [Live 宿主适配器]                [原生单文件 CLI]            |
|  多线程只读排版/绘制    Office.js / WPS / UNO / ONLYOFFICE 零 Python 静态链接工具    |
+=========================================+=========================================+
                                          |
                     唯一稳定公开二进制防火墙：OpenXML::C (ABI 4.x)
                     - 纯 C11 公开头文件，100% 领域能力零 JSON 可达
                     - 仅导出 ~200 个 C 符号，跨编译器/跨 CRT/跨语言二进制稳定
                                          |
                                          v
+===================================================================================+
|               私有 C++23 核心引擎（-fno-exceptions -fno-rtti -fvisibility=hidden）  |
|                                                                                   |
|  +-----------------------------------------------------------------------------+  |
|  | L1 领域、事务与并发内核 (engine/l1_domain)                                    |  |
|  |  - 统一文档实例 (Doc) + 写状态机 + HybridTxEngine (Part-COW / Delta-Undo)     |  |
|  |  - SegmentedAppendPool<T,4096> (SST / StyleSheet 双段 noexcept 发布 + GC)     |  |
|  |  - Per-Part 四态互斥表 + Word/Deck 3层跨边界持久化 IR + Sheet 稀疏列存 Arena    |  |
|  |  - 混合区间增量公式依赖图 + Spill + 无锁 MVCC ReadView + 依赖闭包 ChangeSet    |  |
|  +--------------------------------------+--------------------------------------+  |
|                                         | 单向内部依赖（物理隔离头目录）             |
|                                         v                                         |
|  +-----------------------------------------------------------------------------+  |
|  | L0 打包、安全沙盒与 Schema 引擎 (engine/l0_opc — 严格无环静态 DAG)             |  |
|  |  - OPC ZIP 安全流 / Flat OPC XML / 压缩流直通 / Content-Addressed BlobStore   |  |
|  |  - 迭代式零递归有界 XML Pull / 流式 ECMA-376 差量校验器 / 线性时间正则引擎      |  |
|  |  - 按域分片 Schema 引擎 (v4.0 解环按域 DAG -> v6.0 .rodata 表驱动紧凑内核)     |  |
|  +-----------------------------------------------------------------------------+  |
+===================================================================================+
```

### 物理隔离五根原则

仅靠构建系统的 `PRIVATE` 无法阻止共享 `include/` 根目录下的相对路径穿越。仓库在文件系统层面强制划分为 **5 个物理独立的头文件根**，配合 CI 规范化路径静态图审计（4 个跨层方向违规必须恒为 `0`，未声明私有边恒为 `0`）：

1. `engine/l0_opc/include/`：仅 `engine/l0_opc` 内部及 `engine/l1_domain` 白名单可见；
2. `engine/l1_domain/include/`：仅 `engine/c_api` 实现层可见；
3. `include/openxml/c/`：**唯一对外安装并暴露二进制符号的纯 C11 公开头文件根**；
4. `include/openxml/fluent/`：纯头文件（Header-Only）C++23 RAII 封装，仅允许 `#include <openxml/c/...>`；
5. `protocol/l3_codec/`：可选独立协议库，**仅链接公开目标 `OpenXML::C`**，禁止接触任何内核头或私有符号。

---

## 3. 唯一二进制防火墙：`OpenXML::C` v4.x 与单一真源 IDL

### 3.1 单一 IDL 单向代码生成流水线

为消除“纯 C 能力残缺”与“手写数百个结构体漂移”的结构矛盾，全生态以 **`spec/openxml_v4.idl.yaml`** 作为唯一可编辑真源，实行严格单向代码生成（禁止反向回写）：

```text
                      spec/openxml_v4.idl.yaml
        (操作稳定键 / 领域类型 / 物理单位 / 存在性位图 / 错误域映射)
                                 |
        +------------------------+------------------------+
        |                        |                        |
        v                        v                        v
[include/openxml/c/*.h]  [protocol/l3_codec/]     [多语言绑定与契约验证]
- 100% 能力纯 C11 强类型  - JSON/CBOR/MsgPack      - C++23 / Rust / Python / TS
- 统一受检分发表          - MCP / Agent Catalog    - 4 架构 abi_layout_*.json
- 零序列化库依赖          - 直接编译为 L2 结构体    - 5 类目标机 ABI 负例套件
```

- **关闭 `OPENXML_BUILD_PROTOCOL` 时**：引擎二进制内 **0 个 JSON/CBOR 符号**，纯 C / C++23 / Rust / Wasm 依然拥有 100% 完整文档能力；
- **开启 `OPENXML_BUILD_PROTOCOL` 时**：L3 仅负责将外部声明式请求（JSON/CBOR/MsgPack）直接装填为对应的 L2 强类型结构体并调用同一底层入口，天然保证纯 C 与协议调用在成功、拒绝、回滚与持久化语义上 **100% 同源等价**。

### 3.2 公开 C 头文件模块化布局（10 个正交头）

| 头文件                  | 职责与核心机制                                               |
| ----------------------- | ------------------------------------------------------------ |
| `openxml_abi.h`         | ABI `4.x` 版本宏、跨 32/64 位零空洞 8 字节指针槽宏、`openxml_tribool_t`（`UNSET=0/NO=1/YES=2`）、显式字节长 UTF-8 切片 `openxml_str_t`、带 `elem_stride` 的前向可扩展切片 |
| `openxml_error.h`       | 脱离栈与 TLS 的 `openxml_error_detail_t`（显式错误大类、对象路径、执行阶段、可重试标志，带所属分配域释放入口） |
| `openxml_env.h`         | 实例级 `openxml_env_t`（原子引用计数防 DLL 卸载 UAF、7 项分项内存预算、路径白名单、自定义分配器、FlightRecorder 录屏钩子）、跨线程无回调 `openxml_cancel_t`、编译/运行时能力探测 |
| `openxml_doc.h`         | 唯一文档根句柄 `openxml_doc_t`（持有格式、权限、发布修订、实例代际）、受控借用定位、`openxml_tx_t` 与嵌套保存点、分阶段发布 `openxml_stage_t`、复合幂等键与 Flat OPC 支持 |
| `openxml_blob.h`        | 内容寻址资源池与独立不可变 `openxml_blob_lease_t`（文档关闭后仍安全可读至释放，全链路零 Base64） |
| `openxml_commands.h`    | 由 IDL 生成的全量强类型领域命令族（覆盖全部 Word / Sheet / Deck / Package 操作及 OMML、任务批注、DrawingML 等高阶能力），经 `openxml_cmd_exec` / `openxml_cmd_exec_batch` 统一受检调度 |
| `openxml_stream.h`      | 全家桶有界 O(1) 内存流式游标：Excel 流式读/写、`WordStoryReader`、`SlideReader` 及 `WordStreamWriter` |
| `openxml_sheet_fast.h`  | Sheet 矩形值块高吞吐批量读写（显式区分 `ATOMIC` / `INCREMENTAL` / `DRY_RUN`）、去重 `xf` 样式池、进程内公式求值策略与依赖检视 |
| `openxml_render_view.h` | 固定版本 MVCC 只读视图 `openxml_read_view_t`（扁平 POD 渲染投影、7 级样式与主题色预解析结果）及完整依赖闭包 `openxml_changeset_t` |
| `openxml_session.h`     | 外部宿主（Live / L3）受控会话桥（`Take` 拥有 / `Attach` 原子弱引用防 UAF、三方权限交集、双因子宿主围栏与最小 Patch Intent 输出） |

### 3.3 三类正交 C11 载荷模型与跨架构零空洞对齐

为同时满足纯 C 易用性、前向 ABI 兼容与 Wasm32/Rust/C# 零拷贝 FFI，IDL 严禁“一刀切生成深层指针树”，强制分为三类载荷：

1. **Class A（扁平可扩展命令结构）**：
   - 所有请求携带统一演化头 `openxml_hdr_t { struct_size, abi_minor, flags }` + 自动扩展存在位图 `uint64_t present_bits[N]`；
   - **反破坏铁律**：严禁将可扩展结构体按值嵌套在另一结构体中（一律传指针或经带 `elem_stride` 的切片传递）；
   - **单位规范化铁律**：ABI 严禁混用 Twips / Half-Point / DXA，统一采用带显式单位后缀的标准整数（`_emu`、`_pt100`、`_pct100k`、`_row0`、`_col0`、`_rgba8`）。
2. **Class B（扁平索引节点池 Flat Indexed Node-Pool）**：
   - 用于任意深度递归树载荷（结构化 OMML 数学公式 AST、DrawingML 组合绘图树、富文本 Run 树、复杂图表与层级模板字典）；
   - 通过 3 段连续数组表达树结构：定长 POD 节点数组 `nodes[]`（用 `parent_idx / first_child_idx / next_sibling_idx` 索引，强制拓扑前序 `parent_idx < self_idx` 以便服务端 O(N) 线性验环）、连续 `utf8_pool` 与 `props_pool`；
   - 彻底消除跨边界多级指针封送，一次连续写入即可跨越 Wasm32 线性内存、Rust Slice 与 C# `Span<T>`。
3. **Class C（Arena 托管不透明结果句柄 `openxml_result_t*`）**：
   - 所有复杂结构查询（如 `word.styles.inspect`、`inspect_layout`、`validate_references`、`changeset`）将输出打包于一块受 `env` 记账的 Bump Arena 内，返回只读切片视图，单次 `openxml_result_release()` O(1) 整块释放，杜绝跨 DLL 零散 `free`。
4. **跨 32/64 位零空洞对齐**：所有含指针基元首字段施加 8 字节对齐（`_Alignas(8)`），并在 Wasm32（32 位指针）下追加 4 字节显式无读填充。由此保证 **x64（Win/SysV）、Arm64、LoongArch64、Wasm32 四个目标的 `sizeof`、`alignof` 与每一字段字节偏移 100% 一致**。

---

## 4. 私有核心引擎架构（Internal Engine Architecture）

私有内核全量以 **`-fno-exceptions -fno-rtti`**（MSVC `/EHs-c- /GR-`）编译，以 C++23 `std::expected<T, InternalError>` 配合受 `EnvAllocator` 预算管控的 fallible 基础容器（`ox::Vec`、`ox::FlatMap`、`ox::Arena`）实现“异常永不穿越 C ABI”的编译期物理确定性。

### 4.1 端到端数据流全景

```text
  输入 (ZIP / Flat OPC / 内存 / 流)
    |
    v
[1. 安全解包与零解压目录构建 (l0_base)]
    |-- 拒绝重复 Part URI / 异常重叠 ZIP / 路径穿越 / 膨胀比超 100:1
    |-- 全部 Part 初始停留在 State 0: RawCompressed（零解压、极速打开）
    v
[2. 按需拉起（Per-Part 四态互斥，严禁双真源）]
    |-- 未触碰 Part / 媒体 ----> 永久保持 RawCompressed / BlobStore（保存时压缩流直通）
    |-- 非热标准 XML Part -----> L0CompactDom（解环按域 Schema -> 表驱动紧凑元数据内核）
    |-- 热部件 (sheet/doc/slide)-> 迭代式零递归 Pull-XML 直入 L1DirectIR（彻底绕过 L0 DOM）
    v
[3. 事务写入 (HybridTxEngine)]
    |-- Tier-1 (常规 Part): Part-COW 不可变拓扑克隆
    |-- Tier-2 (巨型独占块): WAL 写前预分配 + noexcept Delta-Undo（结构写前私有重建全部保存点基线）
    |-- 池化资源 (SST/xf): SegmentedAppendPool<T,4096> + PreparePublish 双段去重索引预构建
    v
[4. 原子发布点 (Publishing — 严格 noexcept 零分配)]
    |-- 单次原子切换不可变根指针 (R7 -> R8)：Topology + Pool 水位 + FormulaDepGraph + MVCC Root
    |-- 释放写锁后派发观察者；并发读线程继续无锁读取 V7，新读者读取 V8
    v
[5. 分阶段持久化发布 (Stage -> Finalize)]
    |-- 流式 Schema 差量校验（对比打开基线，截断不掩盖新增错误）
    |-- 未改部件压缩流直通 + 未改 IR 块原样 XML 字节切片直出 + 改动块流式写出
    |-- 文件同目录临时文件 + 期待摘要校验 + 原子替换（返回明确三态结果）
```

### 4.2 L0 打包、安全沙盒与无环 Schema 引擎（`engine/l0_opc`）

1. **双容器与压缩流直通**：原生支持标准 **ZIP OPC** 与 **Flat OPC XML**（`<pkg:package>`）双容器格式；所有二进制媒体（图片/音视频/OLE）按内容 SHA-256 存入不可变 `BlobStore`，事务克隆与多版本快照零拷贝共享，未修改媒体保存时直接搬运原始 ZIP 压缩帧。
2. **严格无环静态 DAG（彻底废除 `RESCAN` / `WHOLEARCHIVE` / `DllMain` 锁）**：
   - 通过代码生成器将 153 份 Schema 中的跨模块共享枚举与转换下沉至 `l0_schema_enums`，将跨模块父类子访问器方法体按业务域切片上移至 `l0_acc_{shared,word,sheet,deck}`，彻底打碎原 14 模块强连通分量；
   - 严禁在静态初始化或 DLL 加载锁内注册 Schema，统一由 `openxml_env_create()` 内通过 `std::call_once` 显式幂等装配，工厂严格按 `(NamespaceURI, LocalName, ParentTypeId, DiscriminatingAttrs)` 联合消歧；
   - 架构演进至 `.rodata` 只读 Schema 元数据表驱动引擎（`ElementDesc[] / AttrDesc[] / ContentModelDFA[]` + 32 字节通用 `CompactXmlNode` Arena）后，彻底淘汰数千个生成的独立 C++ 类，未知未来命名空间节点自动无损往返，并使二进制体积与编译耗时压缩一个数量级。

### 4.3 Per-Part 四态互斥状态机与领域持久化 IR（`engine/l1_domain`）

为了彻底杜绝“L0 DOM 与 L1 IR 双真源同步撕裂”和“双倍峰值内存”，每个 Part URI 在任意版本下**严格互斥地仅处于以下四态之一**：

| Part 状态                    | 适用对象                                                     | 内存与序列化机制                                             |
| ---------------------------- | ------------------------------------------------------------ | ------------------------------------------------------------ |
| **`State 0: RawCompressed`** | 全部未触碰部件与未改媒体                                     | 仅保留 ZIP 原始压缩帧引用与 CRC；零解压内存；保存时压缩流直通 |
| **`State 1: RawBytes`**      | 未知部件及 `write_part_xml` 写入结果                         | 原始未压缩 UTF-8 / 二进制字节切片；逃生舱写热部件时原子切换至此态并投递失效 |
| **`State 2: L0CompactDom`**  | 非热标准 XML（`styles`、`theme`、`charts`、`comments`、`settings` 等） | 紧凑元数据 DOM 表示，完整保真全量 Schema 与未知扩展          |
| **`State 3: L1DirectIR`**    | 高频热部件（`sheet*.xml`、`document.xml`、`header/footer*.xml`、`slide*.xml`） | **由迭代式 XML Pull 解析器直接灌入领域持久化 IR，全程绕过 L0 DOM 实例化；保存时直接流式输出 XML** |

**三大领域持久化内存表示**：
- **Sheet 稀疏分块列存 Arena**：工作表按 256 行切片为不可变共享 `RowTile`，片内采用 SoA 紧凑列向量（稀疏排序列号、`cell_kind`、`payload_u64`、`style_xf`、`dirty_flags`）加稀疏扩展 Sidecar，使 50MB / 50 万行大表峰值内存受控、局部修改仅 COW 极少数 `RowTile`。
- **Word 3 层跨边界持久化 IR**：
  - **Layer 1（Chunked Persistent Block Rope，128 块/片）**：块级序列（Paragraph / Table / SdtBlock / RawOpaqueBlock），稳定 `uid` 优先对齐原生 `w14:paraId`；**未触碰块仅持原 XML 字节切片，保存时字节级原样直出**；
  - **Layer 2（按需物化块内原子流）**：仅被编辑的块解码为 Run / Field / Drawing / OMML / RawOpaqueInline；
  - **Layer 3（一等跨边界区间表 `MarkerRegistry`）**：将非严格树形的跨段落/跨表格标记（`w:bookmarkStart/End`、`w:commentRangeStart/End`、`w:permStart/End`、`w:moveFromRangeStart/End`、`w:ins/del`）独立建模为 `(start_uid, start_off) → (end_uid, end_off)` 区间锚点，在断段、插删列、删段时按精确区间代数自动维护，根绝 XML 标签交叉错位。
- **Deck 分块幻灯片 IR**：按页独立切片，未改幻灯片零解码直通，形状组合树采用扁平 Arena 表示。

### 4.4 事务状态机、池化去重与写前预分配铁律

```text
[*] --> Ready
Ready --> Editing        : 权限交集 + 代际校验 + 预算预留全部通过
Editing --> Restoring    : 失败 / 取消 / dry_run（WAL 预分配保证 noexcept 回滚）
Restoring --> Ready      : 完整恢复（已撤销对象 ID 同代际永不重用）
Restoring --> Quarantined: 极端内部不变量损坏（封存实例仅允诊断释放，既有 ReadView 仍安全可读）
Editing --> Pending      : stage 生成绑定基版的独立 CandidateId（普通读者不可见）
Pending --> Ready        : 候选撤回 / 拒绝 / 过期
Pending --> Publishing   : 复核基版、权限交集与候选完整性通过
Editing --> Publishing   : 直接提交（所有可失败分配、去重索引页、ChangeSet、公式图均在此前完成）
Publishing --> Ready     : 单次 noexcept 原子切换不可变根指针 (R7 -> R8)，解锁后再派发观察者
```

- **WAL 写前预分配与安全保存点升级**：Tier-2 独占块局部写修改前必先预留 Undo 帧与旧值所有权，确保普通 OOM 仅干净中止并返回 `Ready`，绝不误入 `Quarantined`；当结构写触发 Tier-2 → Tier-1 升级时，先在私有暂存内存重建全部活跃嵌套保存点基线并校验一致，失败则丢弃暂存、原 Tier-2 状态毫发无损。
- **池化去重与防 65,490 `xf` 上限**：`SegmentedAppendPool<T, 4096>`（服务 `SharedStrings` 与 `StyleSheet`）在 `PreparePublish` 阶段对不可变分页去重索引执行受影响页 COW 预构建，`Publishing` 阶段零分配切换；常规保存不重排原文件既有索引以守住 T09 无损，当 `xf` 逼近 Excel 65,490 硬上限（阈值 60,000）或长会话空洞率过高且旧视图已推进时，自动触发导出紧缩或 Epoch 内存压缩 GC。
- **四种正交执行模式**：`ATOMIC`（全成全撤，第 2 格即下标 `1` 失败 → `processed=0, failed_index0=1`）、`INCREMENTAL`（保留合法前缀单次发布，第 2 格失败 → `processed=1, failed_index0=1`）、`DRY_RUN`（预演不落版且不消耗幂等键）、`BEST_EFFORT`（仅用于 L3 协议批量编排）。

### 4.5 并发 MVCC 快照、混合区间增量公式与依赖闭包

- **混合三层公式依赖索引**：点依赖表 + **二维 `RowTile` 区间/整行整列监视器**（`=SUM(A:A)` 仅占 1 条列监视记录）+ 易失/动态桶；编辑期修改全部写入带保存点水位的 `TxFormulaOverlay`（保存点回滚 O(1) 截断、零分配），`PreparePublish` 构建不可变新图；支持动态数组 Spill 拓扑求解与 `#SPILL!` 阻塞格自动唤醒及 Tarjan SCC 循环检测。
- **无锁 MVCC 并发读与惰性求值**：`openxml_read_view_t` 强持有固定版本不可变拓扑根与分块快照（`V7` 并发 8 线程读取期间，主线程可无阻塞推进至 `V8..V50`）。在 `LAZY_IMMUTABLE` 模式下，快照头冻结发布期确定性时钟与 PRNG 种子（保证 `=NOW()` / `=RAND()` 跨线程比特级一致），脏公式通过每槽无锁原子状态机 + CAS 发布计算块，TSan 零竞争。
- **完整依赖闭包 `ChangeSet`**：不仅记录文本/单元格值变化，还显式追踪主题、母版、样式继承链、编号定义、隐藏状态、关系与媒体变更；读者漏版本或闭包未知时自动按“元素 → 页/表 → 整文档”逐级扩大重读范围。

### 4.6 分阶段发布与无损往返保障

- **三类输出承诺分列**：① **文件发布**：同目录临时文件 + 协作锁 + 期望原件摘要校验 + 原子替换（Windows 含退避重试），明确区分 `NOT_PUBLISHED / PUBLISHED / OUTCOME_UNCERTAIN`（回执丢失先复读核对摘要）；② **内存发布**：仅在 100% 成功后交付独立缓冲；③ **流式输出**：显式报告短写字节数，需原子性时要求 Sink 提供 `commit/abort` 能力或本地暂存。
- **差量校验与 T09 无损红线**：流式校验器按 `(part_uri, canonical_xpath, error_code, occurrence_count)` 建立打开基线，绝不因报告截断掩盖本次新增错误；未改部件（VBA 宏、Strict 命名空间、`w16cex`、动态数组 `xl/metadata.xml`、SmartArt、未知扩展）保持字节/解压内容摘要 100% 不变。

---

## 5. 外部消费边界、CMake 安装面与下游协同

### 5.1 标准 CMake 消费方式

外部项目（如渲染引擎、原生 CLI、企业后端）**必须**消费已安装的包，严禁引用 `engine/` 内部头文件，严禁绕过隔离边界：

```cmake
find_package(OpenXML CONFIG REQUIRED)

# 1. 纯 C / 跨语言 FFI / 渲染器 / 最小无协议集成（唯一二进制目标）
target_link_libraries(my_renderer PRIVATE OpenXML::C)

# 2. 现代 C++23 原生应用（Header-Only RAII 薄封装，自动传递链接 OpenXML::C）
target_link_libraries(my_workbench PRIVATE OpenXML::Fluent)

# 3. 可选 AI Agent / MCP / JSON-CBOR-MsgPack 声明式协议网关
target_link_libraries(my_agent_gateway PRIVATE OpenXML::Protocol)
```

已安装的三大公开目标定位清晰且严格单向：
- **`OpenXML::C`**：唯一二进制库目标，提供 100% 文档能力、固定版本 MVCC 视图、流式游标与只读 XML Pull 游标（供底层格式工具使用）；
- **`OpenXML::Fluent`**：纯头文件（`INTERFACE`）C++23 领域封装，零 C++ ABI 脆弱性，跨编译器与标准库版本安全；
- **`OpenXML::Protocol`**：可选独立动态/静态库（受 `OPENXML_BUILD_PROTOCOL` 控制），承载由同一 IDL 生成的 JSON / CBOR / MsgPack / MCP 编解码与请求编排。

### 5.2 下游关键生态契约

- **外部渲染消费方**：通过 `openxml_render_view.h` 消费固定版本 `ReadView`（直接获取内核已完成 7 级样式继承/XOR toggle 与主题色解析的有效属性、扁平几何与媒体 `BlobLease`），订阅依赖闭包 `ChangeSet` 实现增量重绘。
- **`OpenXML Live`（Office.js / WPS JSAPI / LibreOffice UNO / ONLYOFFICE）**：通过 `openxml_session.h` 以 `Attach`（控制块原子裁决关闭与入场竞争）或 `Fragment`（Flat OPC XML 选区片段 + 宿主只读样式上下文）接入，操作权限取“文档 × 会话 × 宿主”三者交集并在发布时复检，回写前通过 `host_revision_token + canonical_range_sha256` 双因子围栏防止覆盖冲突，按最小 `LivePatch` 意图写回宿主，严禁在任何内部锁内等待 UI 回调。
- **多语言 SDK 与单文件 CLI**：10 种语言绑定（Tier-1：C11 / C++23 / Python / Rust / TS-Wasm；Tier-2：C# / Go / Java；Tier-3：Swift / ArkTS）与零 Python 单文件原生 CLI 全部基于同一套 IDL 布局清单消费 `OpenXML::C`，并通过同一套语言无关一致性测试向量库验证；Rust 逐句柄经 TSan 实证 `Send`/`Sync`；TS/Wasm 每次分配调用后强制重取线性内存视图防止 `Memory.grow` 悬垂引用。

---

## 6. 共享库、模块化裁剪与二进制分发策略

### 6.1 彻底终结 C++ DLL 导出悬崖

旧版架构将完整 C++ Typed DOM 导出为共享库，导致单个 `openxml.dll` 逼近 MSVC COFF 极限（**~63,468 / 65,535** 导出符号）并深陷跨编译器 ABI、多 CRT 与 `dllimport` 泥潭。

v4.x 采用 **单二进制私有聚合 + 极简 C 符号导出** 策略：
- 内部全部 L0/L1 模块均为静态/OBJECT 目标，编译期隐藏一切 C++ 符号（`-fvisibility=hidden` / 显式 `.def`）；
- 动态库 `libopenxml.{dll,so,dylib}` 与静态库 `libopenxml.a` 仅对外导出精简的纯 C11 `openxml_*` 稳定符号（当前 v4.0 内核为 **126** 个，远低于 PE 上限）；
- 消费者仅链接 `OpenXML::C`，彻底消除符号上限悬崖、重复链接冲突与 C++ STL/CRT 版本绑定。

### 6.2 正交编译裁剪开关与边缘体积预算

支持按部署场景独立裁剪二进制（关闭的领域在运行时对未知节点降级为无损 `OpaqueUnknownXmlElement`）：

| 编译开关                                          | 典型用途与行为                                               |
| ------------------------------------------------- | ------------------------------------------------------------ |
| `OPENXML_ENABLE_WORD` / `SHEET` / `DECK`          | 按需构建单格式引擎（如仅处理 Excel 报表的边缘 Worker，体积骤降） |
| `OPENXML_ENABLE_FORMULA` / `VALIDATOR` / `CRYPTO` | 按需裁减公式求值、ECMA-376 校验或加密/数字签名模块           |
| `OPENXML_BUILD_PROTOCOL`                          | 关闭时零 JSON/CBOR 符号；开启时输出独立的 `OpenXML::Protocol` 库 |
| `OPENXML_THREADING`                               | 设为 `OFF` 时锁与原子折叠为零开销单线程实现，无缝适配 Cloudflare Workers 与无 `SharedArrayBuffer` 浏览器页面 |

---

## 7. 非信任文档安全模型、资源治理与 API 铁律

### 7.1 非信任文档纵深安全基线（默认强制开启）
- **归档安全**：拒绝重复规范化 Part URI；拒绝异常重叠压缩区；默认解压膨胀比上限 `100:1` + 绝对字节预算 + 部件数上限；严格校验路径穿越；永不自动解析外部关系（`TargetMode="External"`）。
- **解析与计算安全**：XML 词法器物理不支持 DTD 与自定义实体（根绝 XXE / Billion Laughs）；100% 迭代式显式栈 Pull 解析（默认最大深度 256，零函数递归，适配 WASI 64KB 极小栈）；零信任 `<dimension>` 与 `w:tblGrid` 声明计数；全面禁用 `std::regex`，正则采用受 `openxml_cancel_t` 步数约束的线性时间自动机（免疫 ReDoS）。

### 7.2 实例级资源治理（`EnvControlBlock`）
- `openxml_env_t` 采用原子引用计数控制块，精确核算 7 项预算（`shared_baseline / private_chunks / undo / staging / decompress / pinned_views / blob_leases`）；
- 所有派生对象（`Doc`、`ReadView`、`BlobLease`、`Result`、`ErrorDetail`）强持有控制块；活跃引用计数 `> 0` 时调用 `openxml_env_destroy()` 默认返回 `OPENXML_ERR_ENV_BUSY`，防止宿主提前卸载 DLL 引发 UAF；
- 监控 `oldest_active_view_id` 与滞留版本差，超限时返回专属错误 `OPENXML_ERR_VIEW_PIN_BUDGET_EXCEEDED` 定位僵尸视图；内置可选 `FlightRecorder` 确定性命令录制钩子用于故障重放与 Fuzz 语料回流。

### 7.3 不可违背的 API 与 ABI 演化铁律
- **严禁 C++ 异常穿越 C 边界**，所有错误经显式非 TLS `openxml_error_detail_t` 返回。
- **严禁在 ABI 4.x 内改变已有结构体字段偏移、枚举整数值或按值嵌套可扩展结构体**；新特性仅允许以尾部追加字段 + `present_bits` + `elem_stride` 或新增独立扩展头增量演进。
- **显式所有权与取消**：凡可能耗时或分配的操作必须接受 `openxml_cancel_t` 与 `env` 预算管控；凡跨边界返回字符串/缓冲必须携带显式字节长与所属释放域入口。
- **严禁为迎合特定业务工作流而膨胀内核表面**：应用级 UI、流程编排与产品工作流一律留在外部生态。

---

## 8. 物理源码归属（Source Ownership）

```text
OpenXML-CPP/
├── spec/
│   └── openxml_v4.idl.yaml      # 全生态唯一可编辑接口真源
├── include/
│   └── openxml/
│       ├── c/                   # [根1] 唯一对外安装的纯 C11 公开头文件 (ABI 4.x)
│       └── fluent/              # [根2] 纯头文件 C++23 RAII 封装 (仅依赖 c/)
├── protocol/
│   └── l3_codec/                # [根3] 可选独立协议库 (JSON/CBOR/MsgPack/MCP，仅链 OpenXML::C)
├── engine/                      # 100% 私有内核 (对外不可见、不安装头文件)
│   ├── l0_opc/                  # [根4] 打包、安全沙盒、Flat OPC、BlobStore、无环/表驱动 Schema
│   ├── l1_domain/               # [根5] 统一文档、HybridTx、MVCC、池、Word/Sheet/Deck 领域与 IR
│   └── c_api/                   # OpenXML::C 导出胶水、IDL 受检分发表与唯一 .def 导出边界
├── bindings/                    # 多语言原生绑定 (Python / Rust / TS-Wasm / C# / Go / Java / Swift / ArkTS)
├── cli/                         # 零 Python 依赖单文件原生 CLI (含可选 openxml mcp 入口)
├── tools/
│   ├── idl_codegen/             # 单向 IDL 编译器 (C11 / L3 / 多语言骨架 / 4架构布局与负例)
│   ├── schema_codegen/          # ECMA-376 Schema 无环解环 / .rodata 表驱动编译器
│   └── audit/                   # 物理 5 根越层审计、符号表 DAG 检查与体积红线门禁
├── tests/                       # T01–T14 故障注入、语言无关一致性向量库、4架构 ABI 负例、Fuzzing
└── docs/
    ├── design/                  # 长期架构文档与正式 ADR（ADR-001 ~ ADR-012）
    └── internal/design-archive/ # 历史规划、演进审计与归档记录
```

---

## 9. 架构演进连续性（v4.0 → v7.0 behind ABI 4.x）

得益于 `OpenXML::C` 单防火墙的强隔离，引擎在对外保持 **`ABI 4.0 → 4.3` 二进制严格向后兼容（历史已编译程序零重新编译直连升级）** 的前提下，内部能力按四代大版本平稳跃升：

| 架构代际      | 对外 C ABI | 防火墙背后核心引擎演进重点                                   |
| ------------- | ---------- | ------------------------------------------------------------ |
| **单边界基线** | `0.4.2`    | **201 ops / 126 C 导出**：编译根物理隔离、按域解环 DAG、单源 IDL 纯 C 与可选 `OpenXML::Protocol`、Flat OPC、HybridTx、Live 会话桥、Header-Only C++23 Fluent 与多语言绑定 |
| **v5.0**      | `4.1.0`    | 防火墙内切换 **Sheet 稀疏 `RowTile` 列存 Arena**（绕过 L0 DOM）+ **混合区间增量公式依赖图 + 动态数组 Spill + 无锁 `LAZY_IMMUTABLE` 并发求值** + `WordStreamWriter` + Epoch 池压缩 GC + Tier-2 SDK 与信创认证 |
| **v6.0**      | `4.2.0`    | 防火墙内切换 **Word/Deck 3 层跨边界持久化 IR** + **`.rodata` 表驱动紧凑元数据引擎**（彻底删除全部生成的 C++ DOM 类，极致压缩 Wasm/移动端体积）+ 完整闭包 `<5ms` 增量渲染 + Tier-3 SDK 与四宿主完备 |
| **v7.0**      | `4.3.0`    | 增量扩展可选协作与合规模块（`openxml_collab.h`）：基于持久 `uid`（`w14:paraId`）的 **CRDT 多人协作合并**、**ECMA-376 Agile 加解密与 XML 数字签名**、结构化 Diff/Patch 原语与 **FlightRecorder 多 Agent 分支沙盒** |
