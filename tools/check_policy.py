#!/usr/bin/env python3
"""OpenXML-CPP Policy-as-Code static gate (stdlib only).

Runs existing repo audits plus diff/all-scoped checks for forbidden ticket/wave IDs,
@file basename consistency, Windows UTF-8 path misuse, engine/ noexcept rules,
merge conflict markers, and src/core/ local include resolvability.
"""

from __future__ import annotations

import argparse
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SOURCE_EXTS = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx"}
FORBIDDEN_ID_RE = re.compile(r"(?:OX4-\d+|RM-CPP-\d+|RM-RENDER-\d+|\bWave\d+\b|\bTower\d+\b)")
AT_FILE_RE = re.compile(r"@file\s+([^\s*]+)")
BAD_FS_PATH_RE = re.compile(
    r"std::filesystem::path\s*\([^)]*(?:string_view|\.text\s*\(\)|\.data\s*\(\))"
)
STD_THREAD_RE = re.compile(r"\bstd::(?:thread(?!::hardware_concurrency\b)|jthread)\b")
ENGINE_EXC_RE = re.compile(r"(?:\bthrow\s+|\btry\s*\{)")
CONFLICT_RE = re.compile(r"^(?:<<<<<<< |=======$|>>>>>>> )", re.MULTILINE)
INC_RE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.MULTILINE)
SKIP_PREFIXES = ("tests/fixtures/", "generated/", "data/")


def fail(rule: str, loc: str, msg: str, fix: str) -> None:
    print(f"[POLICY] {loc} ({rule}): {msg}\n  -> 修复方法: {fix}", file=sys.stderr)


def added_lines(diff_args: list[str]) -> list[tuple[str, int, str]]:
    proc = subprocess.run(
        ["git", "-C", str(ROOT), "diff", *diff_args, "-U0", "--diff-filter=ACMR"],
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="ignore",
        check=True,
    )
    items: list[tuple[str, int, str]] = []
    cur_file = ""
    line_no = 0
    for line in proc.stdout.splitlines():
        if line.startswith("+++ b/"):
            cur_file = line[6:].replace("\\", "/")
        elif line.startswith("@@ "):
            m = re.search(r"\+(\d+)", line)
            line_no = int(m.group(1)) if m else 0
        elif line.startswith("+") and not line.startswith("+++"):
            items.append((cur_file, line_no, line[1:]))
            line_no += 1
    return items


def all_tracked_lines() -> list[tuple[str, int, str]]:
    proc = subprocess.run(
        ["git", "-C", str(ROOT), "ls-files"],
        capture_output=True,
        text=True,
        encoding="utf-8",
        check=True,
    )
    items: list[tuple[str, int, str]] = []
    for rel in proc.stdout.splitlines():
        if any(rel.startswith(p) for p in SKIP_PREFIXES):
            continue
        if Path(rel).suffix.lower() not in SOURCE_EXTS:
            continue
        full = ROOT / rel
        if not full.is_file():
            continue
        for lno, text in enumerate(full.read_text(encoding="utf-8", errors="ignore").splitlines(), start=1):
            items.append((rel, lno, text))
    return items


def check_lines(lines: list[tuple[str, int, str]]) -> int:
    errors = 0
    changed_files: set[str] = set()
    for rel, lno, text in lines:
        if any(rel.startswith(p) for p in SKIP_PREFIXES):
            continue
        ext = Path(rel).suffix.lower()
        if ext not in SOURCE_EXTS:
            continue
        changed_files.add(rel)
        stripped = text.strip()
        if not stripped.startswith("//") and not stripped.startswith("/*") and not stripped.startswith("*"):
            if BAD_FS_PATH_RE.search(text):
                fail(
                    "windows-utf8-path",
                    f"{rel}:{lno}",
                    "禁止直接将 string_view / text() / data() 传入 std::filesystem::path",
                    "改用 engine/ 中的 UTF-8 路径辅助函数。",
                )
                errors += 1
            if rel.startswith("engine/"):
                if STD_THREAD_RE.search(text):
                    fail(
                        "engine-no-std-thread",
                        f"{rel}:{lno}",
                        "engine/ 内核禁止直接使用 std::thread / std::jthread",
                        "改用 ParallelWorkers (engine/l0_opc/ParallelWorkers.hpp)。",
                    )
                    errors += 1
                if ENGINE_EXC_RE.search(text):
                    fail(
                        "engine-noexcept",
                        f"{rel}:{lno}",
                        "engine/ 内核在 /EHs-c- /GR- 下编译，禁止使用 throw / try",
                        "改用 std::expected<T, InternalError> 返回错误。",
                    )
                    errors += 1
        fm = FORBIDDEN_ID_RE.search(text)
        if fm:
            fail(
                "forbidden-id",
                f"{rel}:{lno}",
                f"新增代码/注释包含禁用工单或波次编号 '{fm.group(0)}'",
                "移除编号，改为描述领域对象与不变量。",
            )
            errors += 1

    for rel in sorted(changed_files):
        full = ROOT / rel
        if not full.is_file():
            continue
        base = full.name
        for lno, line in enumerate(full.read_text(encoding="utf-8", errors="ignore").splitlines(), start=1):
            am = AT_FILE_RE.search(line)
            if am and am.group(1) != base:
                fail(
                    "at-file-mismatch",
                    f"{rel}:{lno}",
                    f"@file '{am.group(1)}' 与文件名 '{base}' 不一致",
                    f"改为 '@file {base}'。",
                )
                errors += 1
    return errors


def check_conflict_markers() -> int:
    proc = subprocess.run(
        ["git", "-C", str(ROOT), "ls-files"],
        capture_output=True,
        text=True,
        encoding="utf-8",
        check=True,
    )
    errors = 0
    skip_exts = {".docx", ".xlsx", ".pptx", ".zip", ".png", ".jpg", ".jpeg", ".gif", ".ico", ".wasm", ".whl", ".tgz"}
    for rel in proc.stdout.splitlines():
        p = ROOT / rel
        if not p.is_file() or p.suffix.lower() in skip_exts:
            continue
        if rel.startswith(("data/", "tests/abi/generated/")):
            continue
        text = p.read_text(encoding="utf-8", errors="ignore")
        for m in CONFLICT_RE.finditer(text):
            line_no = text.count("\n", 0, m.start()) + 1
            fail(
                "merge-conflict-marker",
                f"{rel}:{line_no}",
                f"检测到未解决的 Git 冲突标记 '{m.group(0).strip()}'",
                "解决合并冲突并删除冲突标记。",
            )
            errors += 1
    if errors == 0:
        print("OK conflict-markers")
    return errors


def check_core_includes() -> int:
    roots = [
        ROOT / "src/core",
        ROOT / "include",
        ROOT / "src/private",
        ROOT / "engine/l0_opc/include",
        ROOT / "generated/gen_include",
    ]
    errors = 0
    for cpp in sorted((ROOT / "src/core").glob("*.cpp")):
        text = cpp.read_text(encoding="utf-8", errors="ignore")
        for inc in INC_RE.findall(text):
            if (cpp.parent / inc).exists():
                continue
            if any((r / inc).exists() for r in roots):
                continue
            rel = cpp.relative_to(ROOT).as_posix()
            fail(
                "missing-core-include",
                rel,
                f"无法解析本地头文件 '{inc}'",
                "恢复缺失头文件或更新为有效私有头文件路径。",
            )
            errors += 1
    if errors == 0:
        print("OK core-includes")
    return errors


def run_step(label: str, cmd: list[str], fix: str) -> int:
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="ignore")
    if proc.returncode != 0:
        detail = (proc.stderr or proc.stdout).strip()
        fail(label, str(ROOT.name), detail or f"命令退出码 {proc.returncode}", fix)
        return 1
    print(f"OK {label}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="OpenXML-CPP Policy-as-Code static gate")
    parser.add_argument("--staged", action="store_true", help="Inspect staged diff only")
    parser.add_argument("--diff", default=None, help="Inspect diff against base revision")
    parser.add_argument("--all", action="store_true", help="Scan all tracked source files")
    parser.add_argument("--fast", action="store_true", help="Skip slower repo-wide audits")
    args = parser.parse_args()

    errors = 0
    if args.staged:
        errors += run_step("git-diff-check", ["git", "diff", "--cached", "--check"], "清理暂存区的尾随空格或冲突标记。")
        lines = added_lines(["--cached"])
    elif args.diff:
        errors += run_step("git-diff-check", ["git", "diff", args.diff, "--check"], "清理尾随空格或冲突标记。")
        lines = added_lines([args.diff])
    elif args.all:
        errors += run_step("git-diff-check", ["git", "diff", "--check"], "清理工作区尾随空格或冲突标记。")
        lines = all_tracked_lines()
    else:
        errors += run_step("git-diff-check", ["git", "diff", "--check"], "清理工作区尾随空格或冲突标记。")
        lines = added_lines([])

    errors += check_lines(lines)
    errors += check_conflict_markers()
    errors += check_core_includes()

    if not args.fast:
        py = sys.executable
        errors += run_step(
            "idl-compiler-check",
            [py, "-B", "tools/idl_compiler.py", "--check"],
            "修改 spec/openxml_v4.idl.yaml 后运行 python tools/idl_compiler.py 重新生成全部产物。",
        )
        errors += run_step(
            "boundary-audit",
            [py, "-B", "tools/audit_boundary.py"],
            "消除跨层/非法头文件引用或反向依赖，保持单边界分层。",
        )
        errors += run_step(
            "version-sync",
            [py, "-B", "tools/check_version_sync.py"],
            "以 CMakeLists.txt project(OpenXML-CPP VERSION ...) 为单一真源同步版本号。",
        )

    if errors == 0:
        print("check_policy.py PASSED (OpenXML-CPP)")
        return 0
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
