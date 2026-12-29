# 单一边界内核基准

在仓库根目录使用 Release 构建，开启 `OPENXML_BUILD_KERNEL_BENCHMARKS`。目标为 `bench_opc`、`bench_kernel` 和 `bench_save`。Word 和 Sheet 开关分别控制视图读取与矩阵用例。构建步骤见 [CONTRIBUTING.md](../../CONTRIBUTING.md)。

```powershell
$dir = "build/bench-reports/$(Get-Date -Format yyyy-MM-dd)-kernel"
python tools/bench_kernel.py run --build cmake-build-release-dll --out-dir "$dir/before" --label before --reps 7 --warmup 2
# 在同一配置下重建需要比较的内核和基准。
python tools/bench_kernel.py run --build cmake-build-release-dll --out-dir "$dir/after" --label after --reps 7 --warmup 2
python tools/bench_kernel.py compare "$dir/before/baseline.json" "$dir/after/baseline.json" --out "$dir/compare.md"
```

`--filter` 对用例名做子串匹配。可分别用 `save_`、`cabi_view_inspect_`、`xmlpull_parse_` 选取子集。基线与改动版应使用同一套测量代码。报告保留工作树 HEAD、二进制 SHA-256、计时分布和吞吐率。HEAD 不能标识未提交的改动。比较脚本拒绝对比输入哈希不同的同名保存用例。

在常规 Win64 Release 机器上，可单独检查 10,000 段事务的中位耗时。以下命令在耗时达到 200 毫秒时保留报告并返回失败。省略 `--word-append-limit-ms` 时只测量，其他机器可按实际基线选择阈值。

```powershell
python tools/bench_kernel.py run --build cmake-build-v4-bench --out-dir cmake-build-v4-bench/perf-word --filter cabi_word_append_ --warmup 2 --reps 7 --word-append-limit-ms 200
```

## 计量范围

- **Word 连续追加**。用 `--filter cabi_word_append_` 对比 1,000 与 10,000 段。每段包含三个文本运行，中段加粗。一次迭代从打开 Flat OPC 文档开始，在同一显式事务中逐段追加并核对回执，完成 prepare、publish 和句柄释放。该用例用于检查耗时随段落数的增长。跨库 W01 还包括 ZIP 打开、保存和文件写入，二者计时范围不同。

- **Word 书签改名**。用 `--filter cabi_word_rename_` 对比 10 MiB 正文中的 1 个和 200 个 REF 域。打开文档在计时外，每轮开始显式事务、改名并更新锚点和所有引用，核对变更数与草稿版本号（一次部件写入），释放事务回滚。计时不含发布或保存。

- **保存**。Python 在临时目录生成确定性的 OPC 包。每个包有压缩的清单、关系、工作簿和工作表，另有 5 或 10 个各 10 MiB 的不同二进制部件，使用 ZIP STORE。标称大小指二进制负载，`input_bytes` 给出完整包长度。临时目录需要约 300 MiB 可用空间。此场景侧重未改帧直通，不能代表所有大 XML、压缩比或磁盘。
- **端到端**。`save_e2e_*` 从读文件开始，包含打开 ZIP、释放输入缓冲、可选的工作表事务、保存、关闭文档、读取租约、写文件和关闭文件。编辑组用 `openxml_tx_write_xml` 把 A1 从 1 改为 2，经 prepare 和 publish 发布。使用常规文件缓存，没有强制刷盘。`save_zip_*` 单独记录同一轮中的 `openxml_doc_save_zip` 调用。吞吐按输出 ZIP 字节计算。父进程在计时外重新打开每个场景最后一次输出，核对部件清单、CRC、所有部件内容、压缩方式和未改 DEFLATE 帧。
- **峰值常驻内存**。每种大小、编辑模式各运行一个独立子进程。记录进程启动至全部预热和重复结束的高水位。Windows 使用 PeakWorkingSetSize，Linux 使用 ru_maxrss 并换算成字节。两个时间指标共用这一峰值。其他用例的进程峰值可能包含此前用例。Private 是采样时的私有内存。
- **多线程**。共享视图和每线程独立环境及视图分别测 1、2、4、8、16 线程，每次总计 800,000 次查询。每轮包含创建线程、同步起跑、读取样式、访问并释放结果、合并校验和及回收线程。加速比按同组 1 线程耗时除以当前耗时，效率再除以线程数。
- **XML**。16 MiB 工作表计时覆盖打开、拉取全部事件和销毁。该行的 `alloc_ops` 仅计算 `open()` 成功后到 Finished 的环境分配器调用次数。内置存储已计入解析器本身的分配。
- **高基数写回与快照**。`cabi_sheet_matrix_100k_highcard` 使用 100,000 格（50,000 文本格引用 25,000 个含 CJK 与 XML 转义字符的唯一字符串、25,000 数值、12,500 公式与 12,500 布尔，带 64 种 `xf` 样式）测原子矩阵写入与 `SheetPools` 去重。`cabi_sheet_snapshot_100k_highcard` 对同一文档测两次调用 `openxml_doc_snapshot`（查询长度 + 填充预分配缓冲）的展开序列化吞吐。
- **复杂包端到端剖面**。`complex_xlsx_25mb`、`complex_docx_25mb` 和 `complex_xlsx_50mb` 分别构造含样式、多表或段落表格、共享字符串/批注/页眉页脚及随机二进制媒体的确定性 `.xlsx`/`.docx`，用 `--filter complex_` 运行。每个场景独立子进程运行，拆解 `open`、`edit`（`tx_begin + tx_write_xml`）、`prepare`（`tx_prepare + tx_publish`）、`save_zip`、`io`（读盘+写盘）与 `e2e` 耗时及峰值 RSS，预热期确认基线零 schema 问题，计时外校验输出包完整性与未改部件字节级帧直通。

## 工作表依赖传播与合并区域写入

在仓库根目录指定启用 Sheet 的 v4 共享库。每个规模先预热一次，随后用新打开的文档重复计时。输出为 JSON Lines，时间单位为纳秒。

```bash
python -B tests/bench_kernel/sheet_dependencies.py build/engine/libopenxml.so --cases forward reverse fanout ranges return --sizes 128 512 1024 --reps 7
python -B tests/bench_kernel/sheet_dependencies.py build/engine/libopenxml.so --cases matrix plain --sizes 128 512 2048 4096 --reps 5
python -B tests/bench_kernel/sheet_dependencies.py build/engine/libopenxml.so --cases reverse --sizes 16384 --cancel-size 65536 --delay-ms 12
```

- 公式用例的规模是预期失效的公式数，另保留一个无关缓存。正序和逆序链分别修改首行和末行，`fanout` 引用同一单格，`ranges` 使用嵌套矩形，`return` 经过另一张表回到输入表。旧库若未能清除回访缓存会触发断言。
- `matrix` 每行 32 格、一个窗口内合并和一个窗口外合并，写入锚点、跳过从属格。`plain` 附加 12 张指定行数的无公式表，另计同文档第二次写入的耗时。
- 计时包括 Python 调用、C ABI 编辑与隐式事务发布。打开、保存、独立 ZIP 和 XML 校验、重开和预算归零检查均在计时外。取消用例在前台执行编辑，由计时器发出取消信号，记录请求到返回的间隔并检查回滚。若编辑先完成，请增加链长或缩短延迟。
- 内部解析、相交、解压计数与预算峰值需单独插桩。公开 ABI 只提供当前预算和限额。

## 透视表刷新

在仓库根目录运行以下命令。将库路径替换为启用 Sheet 的 v4 共享库。

```bash
python -B tests/bench_kernel/pivot_refresh.py build/engine/libopenxml.so --rows 1000 --tables 2 --warmup 2 --reps 7
```

默认工作簿有 1,000 行数据和 20 列。前 5 列引用 5,000 个不同的共享字符串，后 15 列为数值。同一工作表上的两张透视表共用一个缓存，目标单元格均有显式样式。用 `--tables 1` 可测单表刷新。

每轮重新打开相同的输入包，仅对一次公开命令 `sheet.pivot.refresh_pivot` 计时，输出各轮毫秒数和中位数。最后一轮在计时外保存并核对 ZIP 的 CRC、共享字符串、报表表头、数据、样式与缓存记录数。追加 `--baseline <基线库路径>` 可逐轮交换两个版本的运行顺序，比较中位数。请使用相同的编译选项并暂停其他压测和编译。

## 大包目录、并行压缩与保存点压测

使用 `tests/bench_kernel/package_stress.py` 运行 500/1,000/2,000 部件查找、50 个脏 XML 并行与强制串行保存、20 层嵌套保存点（50 次插行，回滚/提交）以及 1,000 部件 / ~50 MiB 工作簿路径发布压测（计时外由 Python `zipfile` 独立校验目录、CRC 与未改帧）：

```powershell
python -B tests/bench_kernel/package_stress.py --build cmake-build-v4-bench --out cmake-build-v4-bench/stress.json --reps 7 --warmup 2
```

也可直接用 `bench_opc --filter parts_` 单独运行目录查找与 50 脏 XML 压缩对比。

## 共享环境并发基准

Linux 上用 GCC、libstdc++ 和 GNU ld，独立编译 `ConcurrencyBenchmarks.cpp` 与指定源码树的 `BlobStore.cpp`。驱动定义自己的故障注入变量，不链接 `Package.cpp`。两次运行使用同一份驱动。先停止其他压测和编译，在仓库根目录执行以下命令。

```bash
base=ac6f7182be477bd6628038e9ab502a252406f860
out=cmake-build-perf-a/concurrency
mkdir -p "$out/source"
git archive "$base" engine/l0_opc/include/ox/Memory.hpp engine/l0_opc/BlobStore.cpp \
    engine/l0_opc/ParallelWorkers.hpp src/private/openxml/internal/Sha256.hpp | tar -x -C "$out/source"
python tests/bench_kernel/run_concurrency.py --source "$out/source" --out "$out/before"
python tests/bench_kernel/run_concurrency.py --out "$out/after"
```

每组单独启动进程，业务线程在定时前创建。第 0 轮预热，其余默认 31 轮。批次耗时取中位数与最近秩 P95，吞吐取每轮操作数除以中位耗时。每轮在计时外检查 7 项预算归零，记录进程的 `VmHWM`。原始数据在 `*-bench.csv`，汇总在 `summary.csv`。

- `blob` 用 16 个线程模拟各自的文档帧集。共 50,000 个 256 字节唯一帧，全部保留后再逐个命中、核对存储地址并释放。每轮计 100,000 次 intern，包含析构时间。
- `pins` 每轮做 1,048,576 次同线程借还。`leases` 每轮做 524,288 次跨线程借还，每对生产者和消费者用独立队列计数，每批 64 笔，最多 16 批在途。单笔均为 256 字节，两个上限分别为 128 MiB 和 2 MiB。
- `leases_tight` 模拟常驻租约占用大部分预算。计时前先借出部分额度，给每对线程留出一批（16 KiB）的空间。每个生产者等待上一批全部归还才借下一批。操作数、单笔字节数和总上限与 `leases` 一致。计时结束后归还常驻额度并核对账本。
- `open512` 与 `open2048` 用 64 KiB 分块求和模拟工作队列，每个业务线程派发 32 次，每次请求 7 个辅助线程，核验总和。记录每次派发的微秒耗时，范围包括调用线程参与执行和等待完成，不含实际 ZIP 解压、XML 解析和句柄操作。

独立的 `*-probe.csv` 默认记录预热和 5 轮探针。通过链接器包装 `pthread_create` 统计成功创建的辅助线程，按约 100 微秒间隔采样进程线程数（含主线程和采样线程）。本机 `StripeMutex` 为 `std::mutex`，单笔借出调用 `pthread_mutex_lock` 至少 16 次计为一次全分片加锁，不含观测用的 `used()`。固定表版本的桶总数取源码常量 257。仅新表的探针遍历活动桶计数非空桶。无对应观测的数值列填 0。

## Word、Sheet、Deck 编辑对照

三域共享库构建启用测试后，`conformance_domain_edits` 使用仓库中的 Python 绑定执行小样本。另可用同一份[驱动](../conformance/domain_edits.py)测量两个版本的库。以下命令中的两个路径分别指向旧版和新版共享库。

```sh
python -B tests/conformance/domain_edits.py /path/to/before/libopenxml.so --individual --benchmark --rounds 5
python -B tests/conformance/domain_edits.py /path/to/after/libopenxml.so --benchmark --rounds 5
```

- 每轮打开一份新文档，用 `time.process_time_ns()` 计量编辑调用及 Python 封送的进程 CPU 时间。生成输入、打开、验证、保存、重开和 XML 断言都在计时外。每项报告原始毫秒数与中位数。测试不设机器相关的耗时阈值。
- Word 包含 5,000 个 REF 和 5,000 个 SEQ、单段 10,000 次命中、按段落定位的 10,000 个文本节点、500 行 1,000 个单元格与 1,000 行模板。
- Sheet 用 5,000 个不同的单元格格式分别测试跨簿合并和批量加粗，再对 50 张工作表中的 10 个图表各更新 20 个系列。
- Deck 在已有两页的文件中追加 500 页。`--individual` 用 500 次单页命令，默认用一次批量命令，两者的修订次数不同。独立的形状样本包含 100 页，每页 50 个形状，跨页查找末页 ID，再选 10 页逐页增删形状。
- 可用 `--only word`、`--only sheet` 或 `--only deck` 单独运行一个域。
