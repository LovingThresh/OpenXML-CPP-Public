"""Bundled agent skill discovery and interactive installer (``openxml-skill``).

Provides:
- ``openxml-skill install`` (or ``python -m openxml.skill install``) to copy a
  bundled skill into ``~/.agents/skills/`` (user scope), ``./.agents/skills/``
  (project scope), or a custom ``--target`` directory after confirmation.
- ``openxml-skill status`` to inspect installed locations against the active
  wheel version and file checksums.
- ``openxml-skill uninstall``, ``path``, and ``show``.

This module intentionally avoids loading the native OpenXML shared libraries.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.resources
import json
import os
import shutil
import sys
import tempfile
import uuid
from pathlib import Path
from typing import Any, Sequence

DEFAULT_SKILL_NAME = "openxml-office"
METADATA_FILENAME = ".openxml-skill.json"

_IGNORED_DIRS = frozenset({"__pycache__"})
_IGNORED_NAMES = frozenset({".DS_Store", "Thumbs.db"})
_IGNORED_SUFFIXES = (".pyc", ".pyo")


def _package_version() -> str:
    import openxml

    return str(openxml.__version__)


def _validate_skill_name(name: str) -> str:
    if (
        not name
        or name in (".", "..")
        or "/" in name
        or "\\" in name
        or Path(name).name != name
        or "\x00" in name
    ):
        raise ValueError(f"Invalid skill name: {name!r}")
    return name


def _sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _skills_container() -> Path:
    ref = importlib.resources.files("openxml").joinpath("_skills")
    return Path(os.fspath(ref))  # type: ignore[arg-type]


def list_bundled_skills() -> list[str]:
    """Return sorted names of skills bundled inside the ``openxml`` package."""
    root = _skills_container()
    if not root.is_dir():
        return []
    skills = [
        entry.name
        for entry in root.iterdir()
        if entry.is_dir() and not entry.is_symlink() and (entry / "SKILL.md").is_file()
    ]
    return sorted(skills)


def bundled_skill_path(name: str = DEFAULT_SKILL_NAME) -> Path:
    """Return the filesystem directory of a bundled skill."""
    checked = _validate_skill_name(name)
    available = list_bundled_skills()
    if checked not in available:
        choices = ", ".join(available) if available else "(none)"
        raise ValueError(f"Unknown bundled skill {checked!r}. Available: {choices}")
    return _skills_container() / checked


def iter_skill_files(root: Path) -> list[tuple[str, Path]]:
    """Return sorted ``(posix_relpath, path)`` pairs excluding caches and metadata."""
    entries: list[tuple[str, Path]] = []
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = sorted(d for d in dirnames if d not in _IGNORED_DIRS)
        base = Path(dirpath)
        for filename in sorted(filenames):
            if filename == METADATA_FILENAME or filename in _IGNORED_NAMES:
                continue
            if filename.endswith(_IGNORED_SUFFIXES):
                continue
            full = base / filename
            if not full.is_file():
                continue
            rel = full.relative_to(root).as_posix()
            entries.append((rel, full))
    entries.sort(key=lambda item: item[0])
    return entries


def _bundled_manifest(name: str = DEFAULT_SKILL_NAME) -> tuple[Path, str, dict[str, str]]:
    src = bundled_skill_path(name)
    version = _package_version()
    hashes = {rel: _sha256_file(path) for rel, path in iter_skill_files(src)}
    return src, version, hashes


def resolve_skills_root(
    *,
    scope: str | None = None,
    target: str | os.PathLike[str] | None = None,
    home: Path | None = None,
    cwd: Path | None = None,
) -> Path:
    """Resolve the destination skills root directory from ``scope`` or ``target``."""
    if scope is not None and target is not None:
        raise ValueError("Specify either --scope or --target, not both.")
    if target is not None:
        raw = os.fspath(target)
        if not raw.strip():
            raise ValueError("Target directory path must not be empty.")
        return Path(raw).expanduser()
    if scope == "user":
        return (home or Path.home()) / ".agents" / "skills"
    if scope == "project":
        return (cwd or Path.cwd()) / ".agents" / "skills"
    raise ValueError(f"Unknown scope {scope!r}. Expected 'user' or 'project'.")


def _load_metadata(dest: Path, *, expected_name: str) -> dict[str, Any] | None:
    meta_path = dest / METADATA_FILENAME
    if not meta_path.is_file():
        return None
    try:
        data = json.loads(meta_path.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError, json.JSONDecodeError):
        return None
    if not isinstance(data, dict):
        return None
    if data.get("package") != "openxml" or data.get("name") != expected_name:
        return None
    if not isinstance(data.get("package_version"), str):
        return None
    files = data.get("files")
    if not isinstance(files, dict) or not all(
        isinstance(k, str) and isinstance(v, str) for k, v in files.items()
    ):
        return None
    return data


def inspect_installation(dest: Path, *, name: str = DEFAULT_SKILL_NAME) -> dict[str, Any]:
    """Inspect a skill installation directory against the bundled copy."""
    checked = _validate_skill_name(name)
    _, bundled_version, bundled_hashes = _bundled_manifest(checked)

    base: dict[str, Any] = {
        "name": checked,
        "path": str(dest),
        "state": "not_installed",
        "installed_version": None,
        "bundled_version": bundled_version,
        "file_count": len(bundled_hashes),
        "modified_files": [],
        "missing_files": [],
        "extra_files": [],
    }

    if not dest.exists() and not dest.is_symlink():
        return base

    if dest.is_symlink() or not dest.is_dir():
        base["state"] = "invalid_target"
        base["file_count"] = 0
        return base

    actual_files = dict(iter_skill_files(dest))
    base["file_count"] = len(actual_files)

    meta = _load_metadata(dest, expected_name=checked)
    if meta is None:
        base["state"] = "unmanaged"
        return base

    expected_files: dict[str, str] = meta["files"]
    installed_version: str = meta["package_version"]
    base["installed_version"] = installed_version

    missing_files = sorted(rel for rel in expected_files if rel not in actual_files)
    modified_files = sorted(
        rel
        for rel, path in actual_files.items()
        if rel in expected_files and _sha256_file(path) != expected_files[rel]
    )
    extra_files = sorted(rel for rel in actual_files if rel not in expected_files)

    base["missing_files"] = missing_files
    base["modified_files"] = modified_files
    base["extra_files"] = extra_files

    if missing_files or modified_files or extra_files:
        base["state"] = "modified"
    elif installed_version == bundled_version and expected_files == bundled_hashes:
        base["state"] = "up_to_date"
    else:
        base["state"] = "outdated"
    return base


def _write_metadata(dest: Path, *, name: str, version: str, files: dict[str, str]) -> None:
    payload = {
        "name": name,
        "package": "openxml",
        "package_version": version,
        "files": dict(sorted(files.items())),
    }
    text = json.dumps(payload, indent=2, ensure_ascii=False, sort_keys=True) + "\n"
    (dest / METADATA_FILENAME).write_bytes(text.encode("utf-8"))


def _replace_directory(staging: Path, dest: Path) -> None:
    """Atomically swap ``staging`` into ``dest`` with rollback on failure."""
    if not dest.exists() and not dest.is_symlink():
        os.replace(staging, dest)
        return

    parent = dest.parent
    backup = parent / f".{dest.name}.bak-{uuid.uuid4().hex}"
    while backup.exists() or backup.is_symlink():
        backup = parent / f".{dest.name}.bak-{uuid.uuid4().hex}"

    os.replace(dest, backup)
    try:
        os.replace(staging, dest)
    except Exception:
        try:
            os.replace(backup, dest)
        except OSError:
            pass
        raise
    else:
        shutil.rmtree(backup, ignore_errors=True)


def install_skill(
    target_root: Path,
    *,
    name: str = DEFAULT_SKILL_NAME,
    force: bool = False,
) -> dict[str, Any]:
    """Copy a bundled skill into ``target_root / name``."""
    checked = _validate_skill_name(name)
    root = Path(target_root).expanduser()
    if root.exists() and not root.is_dir():
        raise ValueError(f"Target skills root is not a directory: {root}")

    src, version, hashes = _bundled_manifest(checked)
    dest = root / checked
    info = inspect_installation(dest, name=checked)
    state = info["state"]

    if state == "invalid_target":
        raise ValueError(f"Destination exists and is not a directory: {dest}")
    if state in ("modified", "unmanaged") and not force:
        raise FileExistsError(
            f"Refusing to overwrite {state} directory {dest} without --force."
        )

    root.mkdir(parents=True, exist_ok=True)
    staging = Path(tempfile.mkdtemp(prefix=f".{checked}.stage-", dir=str(root)))
    try:
        for rel, file_path in iter_skill_files(src):
            out = staging / Path(*rel.split("/"))
            out.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(file_path, out)
        _write_metadata(staging, name=checked, version=version, files=hashes)
        _replace_directory(staging, dest)
    finally:
        if staging.exists():
            shutil.rmtree(staging, ignore_errors=True)

    if state == "not_installed":
        action = "installed"
    elif state in ("outdated", "up_to_date"):
        action = "updated"
    else:
        action = "overwritten"

    return {
        "name": checked,
        "path": str(dest),
        "action": action,
        "previous_version": info["installed_version"],
        "package_version": version,
        "file_count": len(hashes),
    }


def uninstall_skill(
    target_root: Path,
    *,
    name: str = DEFAULT_SKILL_NAME,
    force: bool = False,
) -> dict[str, Any]:
    """Remove an installed skill directory at ``target_root / name``."""
    checked = _validate_skill_name(name)
    root = Path(target_root).expanduser()
    dest = root / checked
    info = inspect_installation(dest, name=checked)
    state = info["state"]

    if state == "not_installed":
        return {"name": checked, "path": str(dest), "removed": False, "state": state}
    if state == "invalid_target":
        raise ValueError(f"Destination exists and is not a directory: {dest}")
    if state in ("modified", "unmanaged") and not force:
        raise PermissionError(
            f"Refusing to remove {state} directory {dest} without --force."
        )

    shutil.rmtree(dest)
    return {"name": checked, "path": str(dest), "removed": True, "state": state}


def _format_state(info: dict[str, Any]) -> str:
    state = info["state"]
    if state == "up_to_date":
        return f"up to date (v{info['installed_version']})"
    if state == "outdated":
        return f"outdated (v{info['installed_version']} -> v{info['bundled_version']})"
    if state == "modified":
        parts = []
        if info["modified_files"]:
            parts.append(f"{len(info['modified_files'])} modified")
        if info["missing_files"]:
            parts.append(f"{len(info['missing_files'])} missing")
        if info["extra_files"]:
            parts.append(f"{len(info['extra_files'])} extra")
        detail = ", ".join(parts)
        return f"modified (v{info['installed_version']}: {detail})"
    if state == "unmanaged":
        return "unmanaged directory (no openxml metadata)"
    if state == "invalid_target":
        return "invalid target (not a directory)"
    return "not installed"


def _confirm(prompt: str) -> bool:
    answer = input(prompt).strip().lower()
    return answer in ("y", "yes")


def _select_target_root_interactively(name: str, *, verb: str) -> Path | None:
    user_root = resolve_skills_root(scope="user")
    project_root = resolve_skills_root(scope="project")
    user_info = inspect_installation(user_root / name, name=name)
    project_info = inspect_installation(project_root / name, name=name)
    _, version, hashes = _bundled_manifest(name)

    print(f"Skill: {name} (openxml {version}, {len(hashes)} files)")
    if verb == "install":
        print("Installing this skill helps AI coding agents use openxml's safe-editing APIs and recipes accurately.")
    print(f"Select {verb} location:")
    print(f"  [1] User    ({user_root / name}) — {_format_state(user_info)}")
    print(f"  [2] Project ({project_root / name}) — {_format_state(project_info)}")
    print("  [3] Custom directory")
    print("  [0] Cancel")

    choice = input("Choice [0]: ").strip()
    if choice in ("", "0"):
        return None
    if choice == "1":
        return user_root
    if choice == "2":
        return project_root
    if choice == "3":
        raw = input("Enter skills root directory (leave empty to cancel): ").strip()
        if not raw:
            return None
        return Path(raw).expanduser()
    raise ValueError(f"Invalid selection: {choice!r}")


def _write_stdout_utf8(text: str) -> None:
    try:
        sys.stdout.write(text)
    except UnicodeEncodeError:
        sys.stdout.flush()
        sys.stdout.buffer.write(text.encode("utf-8"))
        sys.stdout.buffer.flush()


def _cmd_install(args: argparse.Namespace) -> int:
    name = _validate_skill_name(args.name)
    _, version, hashes = _bundled_manifest(name)

    if args.scope is not None and args.target is not None:
        raise ValueError("Specify either --scope or --target, not both.")
    if args.yes and args.scope is None and args.target is None:
        raise ValueError(
            "--yes requires an explicit destination (--scope user|project or --target <dir>)."
        )

    if args.scope is None and args.target is None:
        if args.dry_run:
            user_root = resolve_skills_root(scope="user")
            project_root = resolve_skills_root(scope="project")
            print(f"[dry-run] Available destinations for {name} (openxml {version}):")
            print(f"  user:    {user_root / name} ({_format_state(inspect_installation(user_root / name, name=name))})")
            print(f"  project: {project_root / name} ({_format_state(inspect_installation(project_root / name, name=name))})")
            return 0
        if not sys.stdin.isatty():
            raise ValueError(
                "No interactive terminal detected. Specify --scope user|project or --target <dir>, plus --yes."
            )
        target_root = _select_target_root_interactively(name, verb="install")
        if target_root is None:
            print("Cancelled; no files were modified.")
            return 0
    else:
        target_root = resolve_skills_root(scope=args.scope, target=args.target)

    dest = target_root / name
    info = inspect_installation(dest, name=name)
    state = info["state"]
    if state == "invalid_target":
        raise ValueError(f"Destination exists and is not a directory: {dest}")

    if args.dry_run:
        action = "install" if state == "not_installed" else "update/overwrite"
        print(f"[dry-run] Would {action} {name} (openxml {version}, {len(hashes)} files) -> {dest}")
        print(f"[dry-run] Current state: {_format_state(info)}")
        return 0

    if args.yes:
        result = install_skill(target_root, name=name, force=args.force)
        print(f"{result['action'].capitalize()} {name} (openxml {result['package_version']}) -> {result['path']}")
        return 0

    if not sys.stdin.isatty():
        raise ValueError(
            "Confirmation requires an interactive terminal. Re-run with --yes to install non-interactively."
        )

    print(f"Skill:       {name} (openxml {version})")
    print(f"Destination: {dest}")
    print(f"Files:       {len(hashes)}")
    print(f"Status:      {_format_state(info)}")
    if state in ("modified", "unmanaged"):
        print("Warning: existing contents will be replaced if you continue.")
        prompt = f"Overwrite existing directory {dest}? [y/N]: "
    else:
        prompt = f"Install {name} to {dest}? [y/N]: "

    if not _confirm(prompt):
        print("Cancelled; no files were modified.")
        return 0

    result = install_skill(target_root, name=name, force=True)
    print(f"{result['action'].capitalize()} {name} (openxml {result['package_version']}) -> {result['path']}")
    return 0


def _cmd_status(args: argparse.Namespace) -> int:
    name = _validate_skill_name(args.name)
    _, version, hashes = _bundled_manifest(name)
    locations: list[tuple[str, dict[str, Any]]] = [
        ("user", inspect_installation(resolve_skills_root(scope="user") / name, name=name)),
        ("project", inspect_installation(resolve_skills_root(scope="project") / name, name=name)),
    ]
    if args.target is not None:
        custom_root = resolve_skills_root(target=args.target)
        locations.append(("custom", inspect_installation(custom_root / name, name=name)))

    if args.json:
        payload = {
            "skill": name,
            "bundled_version": version,
            "file_count": len(hashes),
            "locations": {label: info for label, info in locations},
        }
        print(json.dumps(payload, indent=2, ensure_ascii=False))
        return 0

    print(f"Bundled skill: {name} (openxml {version}, {len(hashes)} files)")
    for label, info in locations:
        print(f"  {label:<8} {info['path']} — {_format_state(info)}")
    return 0


def _cmd_uninstall(args: argparse.Namespace) -> int:
    name = _validate_skill_name(args.name)

    if args.scope is not None and args.target is not None:
        raise ValueError("Specify either --scope or --target, not both.")
    if args.yes and args.scope is None and args.target is None:
        raise ValueError(
            "--yes requires an explicit destination (--scope user|project or --target <dir>)."
        )

    if args.scope is None and args.target is None:
        if args.dry_run:
            user_root = resolve_skills_root(scope="user")
            project_root = resolve_skills_root(scope="project")
            print(f"[dry-run] Available locations for {name}:")
            print(f"  user:    {user_root / name} ({_format_state(inspect_installation(user_root / name, name=name))})")
            print(f"  project: {project_root / name} ({_format_state(inspect_installation(project_root / name, name=name))})")
            return 0
        if not sys.stdin.isatty():
            raise ValueError(
                "No interactive terminal detected. Specify --scope user|project or --target <dir>, plus --yes."
            )
        target_root = _select_target_root_interactively(name, verb="uninstall")
        if target_root is None:
            print("Cancelled; no files were modified.")
            return 0
    else:
        target_root = resolve_skills_root(scope=args.scope, target=args.target)

    dest = target_root / name
    info = inspect_installation(dest, name=name)
    state = info["state"]
    if state == "not_installed":
        print(f"{name} is not installed at {dest}.")
        return 0
    if state == "invalid_target":
        raise ValueError(f"Destination exists and is not a directory: {dest}")

    if args.dry_run:
        print(f"[dry-run] Would remove {dest} ({_format_state(info)})")
        return 0

    if args.yes:
        result = uninstall_skill(target_root, name=name, force=args.force)
        if result["removed"]:
            print(f"Removed {result['path']}.")
        return 0

    if not sys.stdin.isatty():
        raise ValueError(
            "Confirmation requires an interactive terminal. Re-run with --yes to uninstall non-interactively."
        )

    print(f"Destination: {dest}")
    print(f"Status:      {_format_state(info)}")
    if state in ("modified", "unmanaged"):
        print("Warning: local modifications or unmanaged files will be permanently deleted.")
    if not _confirm(f"Remove {dest}? [y/N]: "):
        print("Cancelled; no files were modified.")
        return 0

    result = uninstall_skill(target_root, name=name, force=True)
    if result["removed"]:
        print(f"Removed {result['path']}.")
    return 0


def _cmd_path(args: argparse.Namespace) -> int:
    print(str(bundled_skill_path(args.name)))
    return 0


def _cmd_show(args: argparse.Namespace) -> int:
    skill_md = bundled_skill_path(args.name) / "SKILL.md"
    _write_stdout_utf8(skill_md.read_text(encoding="utf-8"))
    return 0


def main(argv: Sequence[str] | None = None, *, prog: str = "openxml skill") -> int:
    """CLI entry point for ``openxml skill`` / ``python -m openxml.skill``."""
    parser = argparse.ArgumentParser(
        prog=prog,
        description="Install, inspect, or remove the bundled openxml agent skill.",
    )
    sub = parser.add_subparsers(dest="command", required=True)

    def add_name(p: argparse.ArgumentParser) -> None:
        p.add_argument(
            "--name",
            default=DEFAULT_SKILL_NAME,
            help=f"Bundled skill name (default: {DEFAULT_SKILL_NAME})",
        )

    install_p = sub.add_parser("install", help="Copy the bundled skill into an agent skills directory.")
    add_name(install_p)
    install_p.add_argument("--scope", choices=("user", "project"), default=None, help="Install to ~/.agents/skills (user) or ./.agents/skills (project).")
    install_p.add_argument("--target", default=None, help="Custom skills root directory (skill is installed under <target>/<name>).")
    install_p.add_argument("-y", "--yes", action="store_true", help="Install without interactive confirmation.")
    install_p.add_argument("--force", action="store_true", help="Allow overwriting modified or unmanaged directories.")
    install_p.add_argument("--dry-run", action="store_true", help="Show the planned action without modifying files.")

    status_p = sub.add_parser("status", help="Show installation status across default locations.")
    add_name(status_p)
    status_p.add_argument("--target", default=None, help="Optional extra skills root directory to inspect.")
    status_p.add_argument("--json", action="store_true", help="Output status as JSON.")

    uninstall_p = sub.add_parser("uninstall", help="Remove an installed skill directory.")
    add_name(uninstall_p)
    uninstall_p.add_argument("--scope", choices=("user", "project"), default=None, help="Remove from ~/.agents/skills (user) or ./.agents/skills (project).")
    uninstall_p.add_argument("--target", default=None, help="Custom skills root directory.")
    uninstall_p.add_argument("-y", "--yes", action="store_true", help="Uninstall without interactive confirmation.")
    uninstall_p.add_argument("--force", action="store_true", help="Allow removing modified or unmanaged directories.")
    uninstall_p.add_argument("--dry-run", action="store_true", help="Show what would be removed without modifying files.")

    path_p = sub.add_parser("path", help="Print the bundled skill directory path.")
    add_name(path_p)

    show_p = sub.add_parser("show", help="Print the bundled SKILL.md to stdout.")
    add_name(show_p)

    args = parser.parse_args(list(argv) if argv is not None else None)
    handlers = {
        "install": _cmd_install,
        "status": _cmd_status,
        "uninstall": _cmd_uninstall,
        "path": _cmd_path,
        "show": _cmd_show,
    }
    try:
        return handlers[args.command](args)
    except KeyboardInterrupt:
        print("\nCancelled.", file=sys.stderr)
        return 130
    except EOFError:
        print("\nCancelled (unexpected end of input).", file=sys.stderr)
        return 1
    except Exception as exc:  # noqa: BLE001
        print(f"error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
