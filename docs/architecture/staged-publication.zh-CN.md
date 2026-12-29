# v4 候选预览与分阶段发布

**[English](staged-publication.md) | [简体中文](staged-publication.zh-CN.md)**

`openxml_tx_begin` 取得独占写入权。编辑结束后，调用方可继续用
`openxml_tx_prepare` 和 `openxml_tx_publish` 仅发布内存根。若需要预览或交付文件，
从 Editing 直接调用 `openxml_tx_stage`。这条路径会校验草稿和权限，固定候选字节，
再交出独立的 `openxml_stage_t`。原事务句柄可以立即释放，不能再用于修改或提交。

- 包文档支持 ZIP、Flat OPC。命令创建的无包文档使用 SNAPSHOT，内容为诊断 XML 片段。
- `openxml_stage_preview` 给出候选字节的只读租约，须调用 `openxml_blob_release`。
  `openxml_stage_sha256` 把小写十六进制摘要和终止符写入至少 65 字节的缓冲。
- 普通读取仍看见原版本。释放未确认的候选会丢弃修改。`dry_run=1` 会在返回前
  恢复原版本，候选只能预览，不占用幂等键。每条路径都要调用 `openxml_stage_release`。
- 发布前重新检查写权限和基版。发布期间用户回调在文档锁外执行，可以读取原版本。
  并发写入和再次确认会被拒绝。已有视图继续持有原版本。

| 确认入口 | 成功条件 | 失败及重试 |
| --- | --- | --- |
| `openxml_stage_finalize_memory` | 预留租约、切换根后才交出缓冲 | 预算不足时输出为空，仍可释放候选 |
| `openxml_stage_finalize_file` | UTF-8 路径。空指针表示只新建，覆盖须传入原目标的 64 位小写 SHA-256 十六进制串。相同目录下暂存，在协作锁内复查目标并原子替换 | 目标已变返回冲突。Windows 对短时占用退避重试。替换回执不明确时复读目标摘要，第三种内容或无法确认时报告 UNCERTAIN |
| `openxml_stage_finalize_stream` | write 返回接收字节数。可配对提供 commit 和 abort，commit 返回 PublishOutcome | 短写报告实际字节数，有 abort 则撤回。没有事务支持且已写部分数据时报告 UNCERTAIN。commit 明确拒绝才调用 abort |

`openxml_publish_receipt_t` 给出版本、写入字节数、发布结果和重放标志。
对外部效果不确定的请求保留原根和不确定回执。先在接收端核实，禁止自动重写。
协作锁只约束参与相同锁协议的进程。单文件原子可见性不提供跨进程崩溃后的幂等存储。

## 幂等作用域

可省略整个 key。提供 key 时，主体和客户端键分别使用 1–255 字节的 UTF-8。
文档实例、主体、会话代次和客户端键共同确定记录，按文档最多保留 1,024 条。
同一记录再提交时对比候选摘要、格式、交付方式、文件路径和原件摘要。
完全相同则返回首次回执及原版本，不再次切换根或调用写入回调。内容或目的地变更返回冲突。
流接收端由调用方用不同的客户端键区分。新开文档不会继承上一实例的记录。
明确失败不占用键，可在核对目标后重新发起事务。

C 声明由 [IDL](../../spec/openxml_v4.idl.yaml) 生成。
[流回调示例](../../tests/abi/Editing.cpp) 和 [三格式发布回归](../../tests/conformance/publication.py)
覆盖回调重入、拒绝、候选隔离、重复请求和文件竞争。
