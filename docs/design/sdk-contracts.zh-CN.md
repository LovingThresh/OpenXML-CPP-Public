# OpenXML-CPP SDK 契约

**[English](sdk-contracts.md) | [简体中文](sdk-contracts.zh-CN.md)**

## Validation

- Error 与 warning 聚合返回，warning 本身不使结果无效。
- <code>FileFormatVersion</code> 参与 element、attribute、particle 与 Part 约束。
- Markup Compatibility 覆盖 <code>Ignorable</code>、<code>MustUnderstand</code>、
  <code>ProcessContent</code>、preserve directives 与 <code>AlternateContent</code>。
- 元数据使用 namespace/name ID、紧凑排序记录和共享字符串池。
- Validation location 是 owning snapshot，不依赖 DOM pointer 生命周期。
- 子元素次数元数据计入外层 particle 的重复、分支与版本变化；单个子元素的次数
  上下界不能替代完整的内容模型检查。
- 文档根节点不必声明未使用的 relationship 或 markup-compatibility 命名空间。
  配对的批注、权限范围标记共用 ID，匹配的结束标记不算重复定义。

## ZIP 条目读取

读取条目时检查实际字节数与关闭条目的结果，包括空条目的 CRC 校验。读取请求
按固定大小分块，不再按声明的解压尺寸预先分配整个缓冲区。

<code>OpenSettings::packageReadLimits</code> 在包元数据加载前生效，覆盖 Word、
Excel、PowerPoint 的文件及可定位流入口。默认限制为：归档输入 1 GiB、单条目
解压数据 256 MiB、所有条目解压尺寸之和 1 GiB、物理条目数 100,000。
元数据和未使用的条目也计入预算；单项设为 0 表示关闭该项限制。Fluent 和 C
入口使用相同默认值，目前自定义预算通过 C++ packaging API 配置。

ZIP 层先检查目录声明，再在读取时验证实际输出与声明尺寸一致。重复读取同一
Part 不重复扣减总量。流按 64 KiB 分块暂存。保存时重新读取源包沿用打开时的
预算；源包无法安全读取时，保存失败。超限错误通过 Fluent 传递到 C 接口的
<code>OPENXML_E_RESOURCE_LIMIT</code> 和结构化 resource error。

这些是包输入限制，不限制 DOM 额外内存、处理时间、生成输出或并发请求总量。
XML reader 限制与原有 <code>maxCharactersInPart</code> 检查保持独立。

## 包元数据完整性

已有的 content-type 与根关系条目必须通过 ZIP 完整性和 XML 解析检查，文件、
流及模板入口才可成功打开。损坏条目不会被当作不存在。克隆通过读模式打开
副本、加载元数据，并保留源文档的读取预算。

加载关系 XML 时拒绝重复 ID、缺失必填属性及未知 TargetMode。ID 本身按字符串
保留；数字后缀只作为生成不冲突新 ID 的安全提示。关系与 content-type XML
修改后保存时转义属性值，未修改的关系 XML 继续保留原始字节。这些检查不代表
完成了全部 OPC 或 OOXML 规范验证。

## XML streaming

### DOM 与 Part 读取预算

`OpenSettings::xmlReadLimits` 统一用于主 Part 预检、惰性 XML Part 加载、关系与
content-type 元数据及 `FeedData`。默认输入上限 256 MiB、深度 128、节点数
1,000,000、属性数 1,000,000；单项设为 0 表示关闭该项限制。`XmlReader` 也接受
`XmlReadLimits`。字节检查在解析前执行；结构预算在 pugixml 解析后、递归构造
SDK DOM 前迭代检查。这约束可接受的树，不代表限制了解析器全部内存。
保存前检查 DOM 深度与数量，序列化后按同一预算复查 XML。

打开文档时检查主载荷与关系，同时保留 SDK DOM 的惰性加载。已引用 Part 缺失、
ZIP 数据损坏、XML 格式错误与资源超限分别报告；只有新建 Part 才允许没有已有
载荷。惰性加载失败会阻止保存，直到调用方显式修复。`FeedData` 验证成功后才
替换原有根节点，二进制 Part 不要求 XML 解析成功。旧 `maxCharactersInPart`
继续独立作用于加载和 FeedData，不因打开预检而提前物化主 Part。

<code>OpenXmlPartReader</code> 提供 pull-style events 和 input-byte、depth、event、
cancellation limits。输入按块读取，但当前 pugixml backend 仍保留解析树，因此不
宣称 constant-memory parsing。

<code>OpenXmlPartWriter</code> 直接写入 <code>std::ostream</code>，支持 Document
与 Fragment conformance、资源限制、命名空间 scope、event-atomic start tag 和
进度观测。<code>WriteElement</code> 以事件遍历 DOM，不先生成完整
<code>GetOuterXml()</code>。

<code>Close()</code> 报告未闭合结构与 flush 失败。析构只做 best-effort cleanup。

## 结构化错误

新核心操作使用 <code>diagnostics::ErrorInfo</code> owning envelope，包含稳定
domain/category、原始 subsystem code、message、operation、detail、location、
retryability 与 nested cause。

C++ 通过 <code>diagnostics::ErrorException</code> 保留 payload。C ABI 暴露稳定
status 和 last-error view，不把 STL exception constructor 当作跨编译器 ABI。

## Package graph mutation

- 删除 Part 时移除 incoming internal relationships 并使 cache 失效。
- 删除 URI 保持 tombstone，防止 stale cached object 重新出现。
- same-URI replacement 将图重新绑定到替换对象。
- Package save 使用临时文件，并在支持时原子替换。
- relationship 与 Part 修改保持一致完成，失败时提供结构化错误。

## Lossless round-trip 与 import

未修改 Part、<code>[Content_Types].xml</code> 和 package relationship XML 保留原始
字节；dirty 数据从当前模型序列化。未知 Part、relationship、attribute、namespace
和 extension content 必须保持可见、可保存。

<code>OpenXmlPartContainer::ImportPart</code> 是统一运行时入口。跨包复制 payload、
content type 与 relationship type 到唯一 URI；同包创建 graph-safe clone。请求的
relationship ID 可用时保留，冲突在修改前拒绝。

### OPC 包签名与 VBA 部件

包层在重写前检查已提交的关系图。若 OPC 签名源部件关联包签名，重写返回
`PackageError::SignedPackage`。Fluent 返回 `SaveError::SignedPackage`，C ABI
返回 `OPENXML_E_UNSUPPORTED`，并在错误详情中指出 OPC 数字签名。该行为覆盖待保存修改、
流式部件替换和 `SaveAs`。包层对无修改的同路径保存可直接保留原文件字节。使用独立签名
验证器检查密码学有效性。

修改 DOCM、XLSM 和 PPTM 的核心属性时，已有 VBA 部件按原始字节透传，同时保留内容类型
和关联关系。

## ABI 与分发

### URI 分配与保存失败

`OpenXmlPackage::GetUniquePartUri` 同时检查 ZIP 实体条目、已注册 Part 与
content-type override。生成的 Add 方法、Import、Fluent 图片和附件使用同一
冲突检查，保存关闭 ZIP 句柄后仍然有效。没有关系引用的旧条目也保留其名称；
底层显式同 URI 替换是独立操作。

每次保存独占目标目录中的一个临时文件。失败只清理本次临时文件，保留上次
提交的原文件和待保存 Part，允许重试；读取可重新打开源文件。这里保证文件
提交安全，不回滚调用方的内存编辑。核心属性修改纳入统一 Part 写集合，后续
Part 保存失败时仍能重试。需要知道提交结果时必须显式调用 `Save()`。

编辑会话以打开文件或上次成功保存时的版本为基线。源文件变化后，包预算检查仍会报告超限。
通过预算检查的陈旧会话在保存和重试时返回
`PackageError::SaveTargetChanged`，Fluent 返回同名错误，C ABI 返回 `OPENXML_E_CONFLICT`。
调用方需重新打开最新文件再应用编辑。Windows 和 POSIX 上的 SDK 写入者在同一目录内串行执行
最后的版本检查与替换。外部应用应通过调用方的协调机制避开同路径并行保存。

Windows 原子替换遇到短暂的访问、共享或锁定错误时，最多退避等待 150 ms；
持续失败仍然返回错误。文件型 ZIP 写入回填本地 CRC 和大小；原始复制规范化
数据描述符布局，同时保留压缩载荷字节。Flat OPC 导出也枚举未物化的 ZIP
实体条目，避免转换结果依赖 Part 缓存状态。

独立文档兼容性基线（`tests/compatibility/README.md`）通过 C ABI 连续编辑
DOCX/XLSX/PPTX，检查结构和未知 Part 字节保留，并提供 PDF 页数、文本及同渲染器
像素比较。文档包含样本来源和本地发布顺序；小型基线通过不等于完整 Office
兼容性认证。

## 目标契约演进（v4.x）

已评审的 v4.x 架构在私有 C++23 内核中进一步强化上述契约（详见 [architecture-decisions.zh-CN.md](architecture-decisions.zh-CN.md)）：

- **Per-Part 四态互斥（ADR-004）**：每个 Part URI 互斥处于 `RawCompressed`、`RawBytes`、`L0CompactDom` 或 `L1DirectIR`，杜绝双真源；`write_part_xml` 命中热部件时先升级保存点基线并失效下游缓存。
- **无异常与写前预分配回滚（ADR-005 / ADR-006）**：`-fno-exceptions -fno-rtti`，WAL 写前预分配保证 `noexcept` 回滚，严格写状态机与文件发布三态回执（`NOT_PUBLISHED / PUBLISHED / OUTCOME_UNCERTAIN`）。
- **MVCC 与资源账本（ADR-008）**：`EnvControlBlock` 核算 7 项内存预算，活跃引用拒绝卸载（`OPENXML_ERR_ENV_BUSY`），滞留视图超限报 `OPENXML_ERR_VIEW_PIN_BUDGET_EXCEEDED`。
- **非信任输入防护（ADR-009）**：拒绝重复规范化 ZIP 条目与重叠压缩体，默认膨胀比 `100:1`，迭代式显式栈 XML Pull（零递归，默认深度 256），线性时间正则并轮询 `openxml_cancel_t`。

### 嵌入附件

Fluent 在 Windows 上使用系统结构化存储，其他平台写入小于 2 GiB 的 MS-CFB v3 文件，
并使用 PNG 图标。所有平台都无需 Office。OLE 封装失败返回 `IoError`，
不允许把原始附件字节标记为复合文件。
元数据内嵌 NUL 字符返回 `InvalidAdd`，Ole10Native 字段大小超限返回
`ResourceLimitExceeded`。图标回退时同时使用 PNG 字节、`.png` URI 与
`image/png`，原生图标成功时则统一使用 EMF。已有附件 Part 仍可跨平台透传。

本地解析器健壮性检查文档（`tests/robustness/README.md`）记录有界输入变异与
Sanitizer 的运行方式及覆盖范围，不能据此宣称整个 SDK 已通过内存安全检查。

### 分发支持范围

稳定互操作通道是 C ABI。C++ API 支持文档化的 compiler/runtime lane，在正式稳定
发布前仍可演进。generated DOM 按 member-level SDK-in-a-DLL 策略导出。

Office 与 LibreOffice 自动互操作是发布证据，不是 SDK 运行时依赖。
