# OpenXML-CPP 架构决策记录（ADR-001 ~ ADR-012）

**[English](architecture-decisions.md) | [简体中文](architecture-decisions.zh-CN.md)**

> **文档状态**：已评审 v4.x 架构决策（配套 [architecture.zh-CN.md](architecture.zh-CN.md) 与 [c-abi-idl-spec.zh-CN.md](c-abi-idl-spec.zh-CN.md)）。
> **实现状态**：单边界引擎（`201` 项 IDL 操作、`126` 个纯 C 导出、Header-Only C++23 `OpenXML::Fluent`、Python / Rust / TypeScript-Wasm 绑定与可选 `OpenXML::Protocol`）。

---

## 决策速查索引

| ADR 编号 | 决策主题 | 核心裁决 | 当前状态 | 生效代际 |
| :--- | :--- | :--- | :--- | :--- |
| [ADR-001](#adr-001) | 单一 C ABI 二进制边界与五目录根物理隔离 | 物理拆 5 根，仅导出 `OpenXML::C` 纯 C11 符号 | 已实现（126 C 导出） | 核心 |
| [ADR-002](#adr-002) | L0 Schema 静态解环、按域分片与表驱动演进 | 不拆公有 `openxml_schema.dll`；4 域 DAG 切片；后续 `.rodata` 表驱动 | 无环 DAG 已验证；表驱动规划中 | 核心 |
| [ADR-003](#adr-003) | 单一 IDL 与三类 C11 载荷规范（Class A / B / C） | `spec/openxml_v4.idl.yaml` 单向生成；8B 对齐槽 | 201/201 操作已接入并验证 | 核心 |
| [ADR-004](#adr-004) | Per-Part 四态互斥状态机与 Word 三层持久化 IR | 禁止双真源；`write_part_xml` 围栏；`MarkerRegistry` | 四态互斥已落盘；Word 三层 IR 归 v6.0 | v4.0 / v6.0 |
| [ADR-005](#adr-005) | 无异常 C++23 内核与写前预分配 `noexcept` 回滚 | `-fno-exceptions -fno-rtti`；WAL 预分配回滚 | 已在 `engine/` 落盘 | 核心 |
| [ADR-006](#adr-006) | 写状态机、分阶段发布、四种执行模式与复合幂等 | `ATOMIC`/`INCREMENTAL`/`DRY_RUN`/`BEST_EFFORT` | 已在 v4.0 内核落盘 | v4.0 |
| [ADR-007](#adr-007) | 混合区间增量公式依赖图、动态数组溢出与无锁求值 | 点边 + 区间监视 + 易失桶；`LAZY_IMMUTABLE` CAS | v4.0 已支持 132 函数；区间图归 v5.0 | v5.0 |
| [ADR-008](#adr-008) | 去重只增池 `noexcept` 发布、Epoch 压缩与视图治理 | `SegmentedAppendPool<T,4096>`；防 65,490 `xf`；`EnvControlBlock` | 池与预算已落盘；Epoch GC 归 v5.0 | v4.0 / v5.0 |
| [ADR-009](#adr-009) | 非信任文档输入安全基线与持续 Fuzzing 门禁 | 膨胀比 100:1、禁 DTD/XXE、零递归 Pull、线性正则 | 已落盘并配备 libFuzzer 入口 | 核心 |
| [ADR-010](#adr-010) | `OpenXML Live` 宿主协议与渲染视图边界 | Flat OPC + 双因子围栏；7 级样式预解析 + 闭包 `ChangeSet` | Flat OPC 与三域 `ReadView` 已实现 | 核心 |
| [ADR-011](#adr-011) | 模块化裁剪开关、体积门禁与跨架构多语言实证 | 7+1 开关；4 架构；10 语言一致性向量 | Wasm/Linux 探针和 TypeScript/Wasm Word 预览包已验证 | v4.0–v7.0 |
| [ADR-012](#adr-012) | 四代演进路径（v4.0–v7.0）、ABI 预留槽与并行协作 | ABI `4.0→4.3` 增量兼容；4 项预留槽；8 小组并行 | ABI 4.0 预留槽已冻结 | v4.0–v7.0 |

---

<a id="adr-001"></a>
### ADR-001：单一 C ABI 二进制边界与五目录根物理隔离

物理划分为 `engine/l0_opc/include/`、`engine/l1_domain/include/`、`include/openxml/c/`、`include/openxml/fluent/`（Header-Only C++23）、`protocol/l3_codec/` 五个独立根；私有引擎静态聚合为单一 `OpenXML::C`（`-fvisibility=hidden` + 显式 `.def` 导出表），仅导出 `openxml_*` C 符号。废弃外部直连 L0/旧 L1 的路径，底层格式诊断工具改经 `OpenXML::C` 的 Package / 只读 XML Pull 游标接入。

<a id="adr-002"></a>
### ADR-002：L0 Schema 静态解环、按域分片与表驱动演进

基于 153 份 Schema 审计表明，全部循环依赖源自 296 个父类的 3,138 个子访问器方法体、134 个冗余 `#include`、601 处析构依赖与 166 处枚举转换。当前构建已清理 134 冗余头、下沉 166 枚举至 `l0_schema_enums`、按业务域切片上移 3,138 个方法至 `l0_acc_{shared,word,sheet,deck}`、清零残余 96 处析构边并移除 `RESCAN` / `WHOLEARCHIVE` / `DllMain` 装配锁。不拆公有 `openxml_schema.dll`。后续演进计划替换为紧凑 `.rodata` 元数据表与 `CompactXmlNode`。

<a id="adr-003"></a>
### ADR-003：单一 IDL 与三类 C11 载荷规范（Class A / B / C）

以 `spec/openxml_v4.idl.yaml` 为唯一真源单向生成 C11 头、受检分发表、可选 L3 编解码、绑定骨架、4 架构 `abi_layout_*.json` 与 5 类 ABI 负例。指针字段统一 8 字节槽 + Wasm32 4 字节显式填充；载荷分为 Class A（扁平可扩展结构 + `present_bits` + `elem_stride` + 单位后缀）、Class B（扁平索引节点池）、Class C（Arena 托管结果句柄 `openxml_result_t*`）。详见 [c-abi-idl-spec.zh-CN.md](c-abi-idl-spec.zh-CN.md)。

<a id="adr-004"></a>
### ADR-004：Per-Part 四态互斥状态机与 Word 三层持久化 IR

每个 Part URI 互斥处于 `RawCompressed`、`RawBytes`、`L0CompactDom`、`L1DirectIR` 之一，禁止双真源。`write_part_xml` 命中热部件时先升级保存点基线并原子切换为 `RawBytes`。v6.0 为 Word 引入 Chunked Block Rope（128 块/片）+ 按需原子流 + 一等跨边界区间表 `MarkerRegistry`（维护书签/批注/修订区间代数）。

<a id="adr-005"></a>
### ADR-005：无异常 C++23 内核与写前预分配 `noexcept` 回滚

私有引擎以 `-fno-exceptions -fno-rtti`（MSVC `/EHs-c- /GR-`）编译，使用 `std::expected` 与 `EnvAllocator` 管控的 fallible 容器。Tier-2 局部 Delta-Undo 修改前必须预留 Undo 槽位并拷贝旧值，保证回滚 0 次 `malloc`；Tier-2 → Tier-1 升级先在私有暂存重建所有活跃保存点快照。普通 OOM 退回 `Ready`，`Quarantined` 仅用于极端内部不变量损坏。

<a id="adr-006"></a>
### ADR-006：写状态机、分阶段发布、四种执行模式与复合幂等

状态机 `Ready → Editing → (Restoring → Ready | Quarantined) | (Pending → Ready | Publishing) | (Publishing → Ready | Restoring)`。可失败分配全部发生在 `Publishing` 之前；释放写锁后再派发观察者事件。正交执行模式：`ATOMIC` / `INCREMENTAL` / `DRY_RUN` / `BEST_EFFORT`（L3）。文件发布返回 `NOT_PUBLISHED / PUBLISHED / OUTCOME_UNCERTAIN`。复合幂等键 `{ principal_id, session_epoch, doc_instance_id, client_idempotency_key }`。

<a id="adr-007"></a>
### ADR-007：混合区间增量公式依赖图、动态数组溢出与无锁并发求值

三层索引：点边表 + 二维 `RowTile`/整行列监视器（`=SUM(A:A)` 仅 1 条记录）+ 易失/动态桶。编辑写入带 `savepoint_depth` 的 `TxFormulaOverlay`（O(1) 回滚）。四种策略 `MANUAL / ON_PUBLISH / LAZY_IMMUTABLE / EXPLICIT_ONLY`，快照冻结时钟与 PRNG 种子，`LAZY_IMMUTABLE` 通过原子状态机 + CAS 发布计算块。

<a id="adr-008"></a>
### ADR-008：去重只增池 `noexcept` 发布、Epoch 压缩与视图防钉死治理

`SegmentedAppendPool<T, 4096>` 在 `PreparePublish` 预构建受影响索引页，`Publishing` 零分配切换；`xf_count >= 60,000` 触发导出紧缩以规避 Excel 65,490 上限；长会话在旧视图推进且死条目率 `>35%` 时执行 Epoch 压缩。`EnvControlBlock` 核算 7 项预算，活跃租约存在时拒绝 `env_destroy()`，滞留旧视图超限返回 `OPENXML_ERR_VIEW_PIN_BUDGET_EXCEEDED`。

<a id="adr-009"></a>
### ADR-009：非信任文档输入安全基线与持续 Fuzzing 门禁

ZIP 拒绝重复规范化 Part URI 与重叠压缩体，膨胀比上限 `100:1`，阻断路径穿越，禁自动外部 I/O；XML 词法器禁 DTD/XXE，采用零递归显式栈 Pull 解析（默认深度 256）；零信任 `<dimension>` / `w:tblGrid`；禁用 `std::regex`，改用受 `cancel_t` 约束的线性时间正则引擎。24/7 Fuzzing 零容忍。

<a id="adr-010"></a>
### ADR-010：`OpenXML Live` 宿主协议与渲染视图边界

原生支持 `ZIP OPC` 与 `Flat OPC XML` 双容器及 `OPENXML_SESSION_FRAGMENT` 选区会话；双因子围栏 `{ optional host_revision_token, mandatory canonical_range_sha256 }` 与最小 `LivePatch`；锁内禁等 UI 回调。`openxml_render_view.h` 输出已完成 7 级样式继承/XOR toggle 与主题色变换预解析的属性及完整依赖闭包 `ChangeSet`。

<a id="adr-011"></a>
### ADR-011：模块化裁剪开关、体积门禁与跨架构多语言实证

7+1 开关：`OPENXML_ENABLE_{WORD,SHEET,DECK,FORMULA,VALIDATOR,CRYPTO}`、`OPENXML_BUILD_PROTOCOL`、`OPENXML_THREADING`。v6.0 体积门禁：单域 Wasm gzip `<1.5MB`、全量 Wasm `<4.5MB`、原生动态库 `<8MB`。覆盖 x64 / Arm64 / LoongArch64 / Wasm32 及 10 语言 SDK（Tier-1/2/3），均须通过同一语言无关一致性向量库。

<a id="adr-012"></a>
### ADR-012：四代演进路径（v4.0–v7.0）、ABI 预留槽与并行协作边界

ABI `4.0 → 4.3` 增量向后兼容。v4.0 预留 4 项槽位：`password_provider` 与 `OPENXML_ERR_ENCRYPTED_PACKAGE`、`has_digital_signatures`、`openxml_word_writer_t`、`flight_recorder_hook`。8 个工程小组（S1–S8）以 IDL 与内部契约头为唯一跨组接口并行推进。
