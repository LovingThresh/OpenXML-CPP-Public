# v4 内核的资源与命令约定

**[English](kernel-runtime.md) | [简体中文](kernel-runtime.zh-CN.md)**

C 调用者包含 `<openxml/c/openxml_abi.h>`。接口由 `spec/openxml_v4.idl.yaml` 生成（**201** 项操作、**126** 个纯 C 导出符号）。

## 所有权与并发

- 句柄是不透明的进程内代际标识。不可解引用或持久化。注册表按句柄类型和代际分桶，同一桶内的发布和撤销与调用入场互斥。只读视图可并发入场，取得强引用后即释放桶锁。已入场的调用保留强引用直到退出。撤销后再次入场返回 `OPENXML_ERR_STALE_LOCATOR`。调用者仍需确保请求、回执、借用结果的底层内存在使用期间有效。
- `openxml_doc_borrow` 取文档根和已发布版本。使用前以 `openxml_doc_check` 校验。跨文档、版本变化或文档已关闭均拒绝。视图、错误、结果和 Blob 租约独立持有环境。
- `openxml_env_budget` 查询 IDL 的七个账户。分配或保留额度先于修改，释放时归还。每份租约计入所固定的逻辑数据长度及控制块。相同内容仍可共享物理存储。
- `openxml_env_destroy` 返回 `OPENXML_ERR_ENV_BUSY` 时环境仍可用。宿主先停止新入场并等待工作线程，释放所有派生对象，重试销毁所有环境，再检查 `openxml_can_unload()` 返回 1 才可卸载。此门禁不接管操作系统加载器。
- 错误通过 `openxml_error_detail` 读出，路径为只读字节串。按 IDL 分类、阶段和可重试性处理后调用 `openxml_error_release`。无法分配错误对象时保留原返回码。取消令牌单向置位，同一环境的其他线程可请求取消，无回调。取消已提交的操作不会撤回已发布版本。

## 录制与重放

在创建文档前用 `openxml_env_record(env, 1)` 启用。每个文档独立捕获通过参数校验的命令、嵌套池、字符串、步长切片、返回码和版本。输入深拷贝计入 undo 账户，超限时不执行命令。已取消或因资源不足未生效的尝试不进入日志。`openxml_doc_replay(source, &copy)` 在同一环境创建独立文档，按顺序重新分派并核对状态与版本。录制内容可能包含文档原文，仅保存在进程内，随文档释放。

## 包与资源

`openxml_doc_open_zip` 核对 ZIP 目录、规范路径、声明长度与压缩比，持有不可变压缩帧并读取内容类型、根关系及常规主部件。缺少根关系时检查全部 XML；其余已声明 XML 可推迟长度、CRC 与 XML 安全检查至首次读取或替换前基线捕获。需要打开时全量检查 XML 的构建请启用 `OPENXML_STRICT_ZIP_OPEN=ON`。需要核对含二进制在内的全部帧 CRC 时调用 `openxml_package_validate`。未访问帧可直接直通保存。

部件表对规范 URI 建哈希并比对完整键，分叉共享索引直至目录增删。每个槽只持有压缩帧、原始字节、紧凑节点索引或直接区间索引之一，提升失败保留旧表示。同一 ZIP 的视图与草稿共享单槽解压缓存（按原始序号识别，上限 8 MiB 且不超过 `shared_baseline` 额度八分之一），每次调用释放解压工作区，固定视图计入最大可缓存项。

`openxml_doc_part` 和 `openxml_doc_save_zip` 返回独立的 `openxml_blob_lease_t`。调用 `openxml_blob_data` 取得的地址在该租约释放之前有效。文档关闭不收回租约。共享帧按 SHA-256 和逐字节相等共同去重，最后一份引用释放后移出索引。Windows 上的大块优先用系统 SHA-256 实现，不可用时走可移植实现。私有编辑块单独计入 `private_chunks`，跳过哈希与共享索引。即使内容相同，独立写入也分别计费。克隆、视图和保存点仍可按引用共享这些不可变块。

保存重建 ZIP 目录，未改部件原样复制压缩负载，不保证 ZIP 容器头、时间和额外字段逐字节一致。脏 XML 部件复用 `DeflateSession`（`>= 4 MiB` 按 1 MiB 分块并行，多脏部件间并行）。组装缓冲区连同块头先计入 `staging`；仅路径输出的 `copy_package` 通过 `ZipPlan` 流式落盘，避免整包连续内存拷贝。取消和超限均释放暂存块，租约另计逻辑长度。

## 固定读视图与投影失效

`openxml_view_acquire` 在文档锁内固定已发布的实例、版本、部件目录和数据池。包目录每页 32 个槽，事务仅复制页目录并在首次写入时分离对应页。读视图直接共享已发布目录，读取无需再获取文档锁。关闭文档后仍可用 `openxml_view_part` 取得独立租约。新建文档的原型命令使用 `openxml_view_snapshot`，先传空指针和零容量取得所需字节数，再提供缓冲区。对已打开的包调用此接口返回 `OPENXML_ERR_UNSUPPORTED_REQUIRED`。

每个视图按独立保留的逻辑大小占用 `pinned_views`，包含控制块、页与索引容量、变更条目和引用的不可变数据。压缩帧按存储大小计费。两个视图即使共享一个版本也各自扣款。超限返回 `OPENXML_ERR_VIEW_PIN_BUDGET`，输出为空，已有视图仍有效。可用 `openxml_doc_view_pins` 查看当前文档的视图数、最老视图标识、固定版本及其与当前版本的差值。标识只用于诊断，不能按数值排序。调用 `openxml_view_release` 后，最后一个已入场的读取退出时归还额度。另取的 Blob 租约独立计费和释放。

将旧视图的 `openxml_view_borrow` 结果传给新视图的 `openxml_view_changes`。不同实例或未来版本返回 `OPENXML_ERR_STALE_LOCATOR`。同一版本返回 `NONE`。每个根仅保留最近一次发布的直接变化，按部件顺序列出 URI、代际和原因。同一部件多次写入只列一次。条目中的 URI 借用自新视图，需在释放前复制或用完。

- `PARTS` 表示可按列出的部件重读并重绑来源。覆盖 Word 正文/幻灯片单处字面 RGB 改动，以及 Deck 母版/版式/主题写与克隆版式的精确依赖闭包失效（无关部件零失效）。纯文本指纹相同仍须重绘。
- `DOCUMENT` 表示整文档重读。共享样式、主题、母版、关系、内容变化、未知依赖或版本断档均使用此范围。条目只说明直接原因，空列表也可能需要整文档重读。
- `count` 是可报告总数，`reported` 是已写入数。可先用零容量查询。出现 `truncated` 时按 `DOCUMENT` 处理，或在同一视图上用足够容量重查。

## Flat OPC 与选区

`openxml_doc_open_flat` 接受 UTF-8 Flat OPC XML。用 `OPENXML_SESSION_PACKAGE` 打开完整包，用 `OPENXML_SESSION_FRAGMENT` 打开 Word 选区。通过 `openxml_doc_session` 查询模式。选区要求 `/word/document.xml` 具有 Word 文档根和唯一的直属正文，允许写回此部件，样式等上下文只读。保存用 `openxml_doc_save_flat` 或 `openxml_doc_save_zip`，返回值按 Blob 租约规则释放。

读取时按命名空间解析容器，为独立 XML 部件补齐继承声明，核对内容类型并严格解码二进制。由 ZIP 导出的 Flat OPC 以可忽略的 `ox-manifest` 和 `ox-prolog` 处理指令保留原始内容类型清单、BOM 与 XML 声明。两者按不可信输入重新检查。第三方若删除它们，仍能按部件类型重建清单，但可能失去原始清单和声明的字节形式。往返比较解包后的部件内容，经过 Flat OPC 的媒体不承诺保留压缩编码。

## 隔离写入与版本发布

1. 以 `openxml_tx_begin(doc, &borrow, &tx)` 检查预期版本并取得独占写权。传入空的预期版本表示以当前根开始。写入期间普通读取和保存仍只访问已发布版本。`openxml_view_acquire` 固定当时版本，`openxml_view_part` 可在文档关闭后继续取部件。
2. 对已有包使用 `openxml_tx_write_xml` 替换存在的 XML 部件，或通过 `openxml_cmd_exec` 执行全部 201 项已接入的 Package / Word / Sheet / Deck 命令。未传事务时单条写命令隐式提交。
3. `openxml_tx_savepoint` 产生单调递增的标识。`openxml_tx_rollback_to` 撤销至该点，同时消费该点及其后的标识和录制记录。原始 XML 的局部文本变化按部件保留首次改写前的引用。结构变化在私有空间重建各保存点的分页目录，成功后再放弃局部撤销信息。
4. `openxml_tx_prepare` 完成校验、池索引和变更集构造，返回候选标识并进入 Pending。`openxml_tx_publish` 校验该标识、基线和写权限，在文档锁内以无分配交换一次性发布。一个有写入的事务只推进一个版本。错误的候选标识允许用正确值重试。`openxml_doc_restrict_writes` 单向收紧权限，已准备的候选也不能绕过。
5. 编辑执行失败或准备失败会丢弃候选。调用者可主动 `openxml_tx_rollback`，所有路径都需 `openxml_tx_release`。普通预算不足或取消可重新开事务。恢复时若发现已发布根被破坏，文档进入 Quarantined，原有固定视图仍可读。`openxml_doc_state` 查询状态和已发布版本。

## 工作表批量读写

包含 `<openxml/c/openxml_sheet_fast.h>` 即可使用 C11 内联入口。它们复用 IDL 的命令、校验与句柄。工作簿路径为 `xl/workbook.xml`，按 `sheet:0` 起的序号或工作表名解析内部关系。未知定位不回退。合成文档只接受 `sheet:0`。

- `openxml_sheet_matrix_anchor` 只接收一个 A1 地址。解析失败时原请求不变，调用方须检查返回码。直接构造请求时行列起点从零开始，末格为 `(1048575, 16383)`。行列数均须为正，按行优先提供恰好覆盖矩形的切片，允许对齐的扩展步幅。
- `openxml_sheet_write_matrix` 支持取消。尺寸、切片、枚举或 UTF-8 预检不通过时整条拒绝。执行中遇到非法值，`failed_index0` 指向首个出错元素。隐式事务的 ATOMIC 撤销全部，INCREMENTAL 只提交合法前缀，DRY_RUN 不提交也不录制。显式事务按外层约定在命令错误时整体回滚。成功时失败位置为 `UINT64_MAX`。
- 无样式的 BLANK 跳过原值。空串、零和 false 为三种不同的值。默认保留原有单元格样式，可显式指定已有的 xf。写入文本采用 inlineStr。公式允许带前导等号，检查空表达式、引号和括号，不计算结果。
- `openxml_sheet_read_matrix` 在固定视图上读取至多 1,048,576 格。用 `openxml_result_as_value` 取得版本和 `rows` 二维数组。空白、数字、布尔分别为 NIL、NUMBER、BOOL，文本、错误字面量和带等号的公式为 TEXT。字符串池按长度读取，最后调用 `openxml_result_release`。范围查询还能选择 `include_style_id` 取得同形状的 `style_ids`。
- `append_rows` 从最后一个物理行之后追加矩形数组。越界时整批拒绝。`clear_range` 支持 contents、formats、all。`copy_range` 在同表按源快照复制到单格锚点，重叠时按复制前的值读取，默认平移相对 A1 引用。仅复制值时使用已存公式缓存。
- 与已声明的数组、共享公式或数据表范围相交的内容修改返回冲突。当前 v4.0 内核已支持 132 个公式函数与别名、数组常量与 `SUMIFS`/`XLOOKUP`/`FILTER`/`UNIQUE`/`NPV`/`XIRR`/`SUMPRODUCT`/`TEXT` 求值、透视表四部件维护及图表读改对称（未知函数保留原缓存）；稀疏 `RowTile` 列存 Arena、混合区间增量公式图与无锁 `LAZY_IMMUTABLE` 并发求值将在 v5.0 演进。

## XML 事件与内存

`XmlPull::next()` 返回的名称、属性和解码值只在下一次拉取前有效。解析器内缓存短展开名，命名空间声明进栈和出栈时使旧缓存失效。普通属性直接借用输入字节，短前缀属性和转义值使用内置缓冲。超过 32 个属性、过长的展开名或解码结果按需使用 `decompress` 预算。单个标签最多接受 4096 个属性，包含命名空间声明。默认命名空间只作用于元素，属性按展开名查重。

[内核基准与复测方法](../../tests/bench_kernel/README.md)覆盖保存耗时、峰值常驻内存、每次拉取期间的分配和并发读取。

## 流式差量校验

`openxml_doc_validate` 的第二个参数为空时检查已发布版本，传入当前事务时检查草稿。打开包时按部件保存诊断多重集。比较键使用规范部件路径、展开后的元素和属性名、子节点位置与错误类型。同一错误重复出现时逐次匹配。历史基线保持到重新打开文档。纠正一项历史错误不能抵消另一处新增错误。改变节点位置可能使同一历史错误被视为新增。

`historical`、`current`、`introduced` 始终是完整计数。传入零容量可只取统计，`reported` 和 `truncated` 描述实际输出。准备阶段有新增错误时返回 `OPENXML_ERR_VALIDATION`。明细的 `path_id` 是缩短的定位指纹，内部比较使用完整指纹。

构建时 `tools/stream_schema.py` 从仓库 Schema 提取无歧义的必填项、标量类型、枚举和简单子序列约束。多个类型共用展开名时取公共约束，开放扩展、复杂选择组和跨部件语义仍须专项校验。解析阶段独立约束 XML 深度、属性数量、工作表坐标和表格列元信息。声明的维度不用于预分配矩阵。

独立 C 与 C++ 验证样例见 [`samples/`](../../samples/README.md)。
