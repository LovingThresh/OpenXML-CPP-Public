# Security Policy / 安全策略

**[English](#supported-versions) | [简体中文](#支持的版本)**

## Supported Versions

| Version | Supported |
| --- | --- |
| `0.4.x` (`main`) | Yes |
| `< 0.4.0` | No |

## Reporting a Vulnerability

**Please do not report undisclosed security vulnerabilities in public GitHub issues, pull requests, or discussions.**

OpenXML-CPP parses untrusted OOXML ZIP archives and XML payloads. If you discover a security issue (such as a memory safety bug, parser crash/DoS, decompression bomb bypass, XXE/DTD handling flaw, path traversal, or archive overwrite risk):

1. **Preferred**: Open a private advisory via GitHub's **Security → Report a vulnerability** tab (Private Vulnerability Reporting).
2. **Alternative (Email)**: Send details to `liuyegugugaga@gmail.com` with the subject `[Security] OpenXML-CPP: <brief summary>`.
3. Include:
   - Affected commit SHA or release version and platform/compiler
   - Minimal reproducer input (sanitized — no confidential or customer data)
   - Steps to reproduce and expected security impact
4. We aim to acknowledge reports within **3 business days**, triage severity promptly, and coordinate a fix before public disclosure.

## Built-In Hardening

- Explicit resource budgets for archive input size, single-entry size, cumulative uncompressed size, decompression ratio, entry count, and XML nesting depth
- DTD / external entity rejection in streaming XML readers
- Exception-free, RTTI-free isolated kernel (`engine/`) compiled behind a strict C ABI boundary
- LibFuzzer harnesses under [`tests/fuzz/`](tests/fuzz/) for package parsing and protocol dispatch

---

## 支持的版本

| 版本 | 是否维护 |
| --- | --- |
| `0.4.x`（`main`） | 是 |
| `< 0.4.0` | 否 |

## 漏洞上报方式

**切勿在公开的 GitHub Issue、PR 或 Discussions 中披露未修复的安全漏洞。**

OpenXML-CPP 直接解析外部不可信的 OOXML ZIP 压缩包与 XML 内容。如发现内存安全、解析崩溃/拒绝服务、解压炸弹绕过、XXE/DTD 处理缺陷、路径穿越或归档覆盖风险：

1. **首选**：通过仓库 **Security → Report a vulnerability**（GitHub 私密漏洞报告）提交。
2. **备选（邮件）**：发送至 `liuyegugugaga@gmail.com`，标题注明 `[Security] OpenXML-CPP: <简述>`。
3. 请附上：
   - 受影响的提交 SHA 或版本号、平台与编译器
   - 最小复现输入（请确保已脱敏，不含涉密或客户数据）
   - 复现步骤与预期安全影响
4. 我们目标在 **3 个工作日内** 确认收到报告，评估风险等级并在协调修复后再公开披露。

## 内置安全防护

- 对归档输入总大小、单条解压大小、累计解压总量、解压比、条目总数与 XML 嵌套深度均设显式配额
- 流式 XML 读取器默认拒绝 DTD 与外部实体
- 内核（`engine/`）在无异常、无 RTTI 隔离边界下编译，仅暴露纯 C ABI
- [`tests/fuzz/`](tests/fuzz/) 提供包解析与协议分发的 libFuzzer 测试入口
