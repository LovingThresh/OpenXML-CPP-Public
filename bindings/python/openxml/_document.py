"""Word document editing, content snapshots, reports, and validation (L3 + L2 v2)."""

from __future__ import annotations

import copy
import ctypes
import json
import os
import shutil
from collections import Counter
from collections.abc import Callable, Sequence
from dataclasses import dataclass
from typing import Any, Iterable, Mapping, TypeVar

_SessionT = TypeVar("_SessionT", bound="SessionBase")

from ._cabi import (
    CANDIDATE_VALIDATOR_CALLBACK,
    OPENXML_ERROR_CONFLICT,
    OPENXML_ERROR_INVALID_ARGUMENT,
    OPENXML_ERROR_NOT_FOUND,
    OPENXML_ERROR_PARSE,
    REPORT_KIND_NAMES,
    CabiError,
    HandleClosed,
    agent_error_outcome_name,
    agent_error_status,
    cabi,
)
from ._document_results import (
    Segment,
    RunSegment,
    Unit,
    OutlineEntry,
    _VALIDATION_CATEGORIES,
    ValidationError,
    ValidationDiff,
    Report,
    ValidationResult,
    CommitResult,
)
from .units import Length
from ._word_refs import FillResult, ParagraphRef, Run, WordTableRef, _index, _sequence, _text


def _encode(text: str) -> bytes:
    return text.encode("utf-8")


def _path(target: str) -> str:
    return os.fspath(target)


def _raise_if_envelope_failed(resp: dict[str, Any], context: str = "") -> None:
    if resp.get("status") == "ok":
        return
    errs = resp.get("errors") or []
    first = errs[0] if errs else {}
    code = str(first.get("code", ""))
    msg = str(first.get("message", "")) or f"{context} failed"
    if context and context not in msg:
        msg = f"{context}: {msg}"
    raise CabiError(agent_error_status(code), msg)


# Preserve the public import path used for introspection and pickling.
for _result_type in (
    Segment,
    Unit,
    OutlineEntry,
    ValidationError,
    ValidationDiff,
    Report,
    ValidationResult,
    CommitResult,
):
    _result_type.__module__ = __name__
del _result_type


class SessionBase:
    """Base context-managed L3 document session shared by Word, Sheet, and Deck."""

    _kind_label: str = "session"

    def __init__(
        self,
        session_id: str,
        path: str,
        revision: str,
        *,
        disk_sha256: str | None = None,
        read_only: bool = False,
        owns_session: bool = True,
    ) -> None:
        self._session_id: str | None = session_id
        self.path = path
        self._revision = revision
        self._disk_sha256 = disk_sha256
        self._read_only = bool(read_only)
        self._owns_session = bool(owns_session)

    @property
    def read_only(self) -> bool:
        return self._read_only

    def _require_writable(self, action: str) -> None:
        _ = self.session_id
        if self._read_only:
            raise CabiError(
                OPENXML_ERROR_CONFLICT,
                f"{self._kind_label} session is read-only (cannot {action})",
            )

    @property
    def disk_sha256(self) -> str | None:
        return self._disk_sha256

    @property
    def session_id(self) -> str:
        if not self._session_id:
            raise HandleClosed(f"{self._kind_label} session is already closed")
        return self._session_id

    @property
    def closed(self) -> bool:
        return self._session_id is None

    @property
    def revision(self) -> str:
        return self._revision

    def close(self) -> None:
        if self._session_id:
            sid = self._session_id
            self._session_id = None
            if not self._owns_session:
                return
            try:
                cabi().call_json(
                    cabi().package_close_json,
                    _encode(json.dumps({"session_id": sid, "discard_changes": True})),
                )
            except Exception:
                pass

    def __enter__(self) -> Any:
        return self

    def __exit__(self, *_: object) -> None:
        self.close()

    def __del__(self) -> None:
        try:
            self.close()
        except Exception:
            pass

    def _apply_batch(self, payload: Mapping[str, Any] | str, kind: int) -> Report:
        # Pass raw requests through unchanged: json.loads would collapse duplicate
        # keys before the native parser can reject an ambiguous write.
        if isinstance(payload, str):
            if "\x00" in payload:
                raise CabiError(OPENXML_ERROR_PARSE, "Unexpected NUL in JSON request")
            request = payload
        else:
            req = dict(payload)
            req.setdefault("protocol_version", "2.0")
            request = json.dumps(req)
        api = cabi()
        resp = api.call_json(api.package_apply_json, _encode(self.session_id), _encode(request))
        status = resp.get("status")
        if status in ("failed", "rolled_back"):
            errors = resp.get("errors") or []
            first = errors[0] if errors else {}
            code = str(first.get("code", ""))
            msg = str(first.get("message", "Apply rejected"))
            if status == "failed" and code in (
                "E_PARSE", "E_SCHEMA", "E_VERSION", "E_PROTOCOL_VERSION_UNSUPPORTED", "E_UNKNOWN_OP", "E_LIMIT",
            ):
                raise CabiError(agent_error_status(code), msg)
        current = resp.get("current_document_version") or resp.get("document_version")
        if current:
            self._revision = str(current)
        return Report(resp, kind)

    def _apply_package(self, ops: list[dict[str, Any]], *, expected_version: str = "", atomicity: str = "all_or_nothing") -> dict[str, Any]:
        req: dict[str, Any] = {"protocol_version": "2.0", "atomicity": atomicity, "ops": ops}
        if expected_version:
            req["expected_version"] = expected_version
        resp = cabi().call_json(
            cabi().package_apply_json,
            _encode(self.session_id),
            _encode(json.dumps(req)),
        )
        if resp.get("document_version"):
            self._revision = str(resp["document_version"])
        return resp

    def save(
        self,
        *,
        validator: Callable[[Any], Any] | None = None,
        force: bool = False,
        expected_disk_sha256: str | None = None,
        overwrite: bool = True,
    ) -> None:
        """Atomically write the package to :attr:`path` with optional disk conflict checks
        and an optional pre-publish read-only candidate validator."""
        self._require_writable("save")
        if validator is not None:
            cr = self.commit(
                validate=False,
                validator=validator,
                force=force,
                expected_disk_sha256=expected_disk_sha256,
                overwrite=overwrite,
            )
            if not cr.ok:
                msg = cr.error_message or "; ".join(cr.business_errors) or f"{self._kind_label}.save({self.path}) failed"
                raise CabiError(agent_error_status(cr.error_code or "E_CONFLICT"), msg)
            return
        req: dict[str, Any] = {
            "session_id": self.session_id,
            "path": self.path,
            "overwrite": bool(overwrite),
            "atomic": True,
        }
        effective_sha = (
            expected_disk_sha256
            if expected_disk_sha256 is not None
            else (None if force else self._disk_sha256)
        )
        if effective_sha:
            req["expected_sha256"] = effective_sha
        resp = cabi().call_json(
            cabi().package_save_json,
            _encode(json.dumps(req)),
        )
        _raise_if_envelope_failed(resp, f"{self._kind_label}.save({self.path})")
        if resp.get("document_version"):
            self._revision = str(resp["document_version"])
        if resp.get("sha256"):
            self._disk_sha256 = str(resp["sha256"])

    def commit(
        self,
        *,
        path: os.PathLike[str] | str | None = None,
        validate: bool | str = True,
        clone_errors: str = "allow_inherited",
        validator: Callable[[Any], Any] | None = None,
        force: bool = False,
        expected_disk_sha256: str | None = None,
        overwrite: bool = True,
        max_errors: int = 50,
        raise_on_error: bool = False,
        repair: bool = False,
    ) -> CommitResult:
        """Stage a temporary candidate, independently reopen and validate it, run an optional
        read-only business validator callback, and atomically commit only if all checks pass.

        ``validate`` accepts ``True``/``"strict"`` (block on any structural error),
        ``"new_only"`` (block only on errors introduced relative to the opened file),
        or ``False`` (skip structural validation).

        ``clone_errors`` controls how ``validate="new_only"`` treats defects duplicated onto
        cloned parts/nodes (e.g. ``duplicate_slide``): ``"allow_inherited"`` (default) matches
        normalized error signatures against baseline errors; ``"strict"`` requires exact
        ``(part_uri, path, message)`` matches.

        Set ``repair=True`` to prune dangling internal relationships (and matching stale
        ``[Content_Types].xml`` overrides) before staging the candidate archive.

        Set ``raise_on_error=True`` to raise :class:`CabiError` instead of returning a
        ``CommitResult(ok=False)``.
        """
        _ = self.session_id
        if not isinstance(repair, bool):
            raise TypeError("repair must be a bool")
        if validator is not None and not callable(validator):
            raise TypeError("validator must be callable")
        if isinstance(validate, bool):
            do_validate = validate
            validate_mode = "strict"
        elif isinstance(validate, str) and validate in ("strict", "new_only"):
            do_validate = True
            validate_mode = validate
        else:
            raise ValueError(f"validate must be bool, 'strict', or 'new_only', got {validate!r}")
        if clone_errors not in ("allow_inherited", "strict"):
            raise ValueError(f"clone_errors must be 'allow_inherited' or 'strict', got {clone_errors!r}")
        target = _path(os.fspath(path)) if path is not None else self.path
        if self._read_only:
            result = CommitResult(
                ok=False,
                committed=False,
                verified=False,
                stage="prepare",
                path=target,
                sha256="",
                byte_length=0,
                conflict=False,
                retryable=False,
                error_code="E_CONFLICT",
                error_message=f"{self._kind_label} session is read-only (cannot commit)",
                validation=None,
                business_errors=(),
            )
            if raise_on_error:
                result.raise_for_status()
            return result
        same_target = path is None or os.path.abspath(target) == os.path.abspath(self.path)
        effective_sha = (
            expected_disk_sha256
            if expected_disk_sha256 is not None
            else (None if (force or not same_target) else self._disk_sha256)
        )
        req: dict[str, Any] = {
            "session_id": self.session_id,
            "path": target,
            "overwrite": bool(overwrite),
            "validate": do_validate,
            "max_errors": int(max_errors),
        }
        if do_validate and validate_mode != "strict":
            req["validate_mode"] = validate_mode
            req["clone_errors"] = clone_errors
        if effective_sha:
            req["expected_sha256"] = effective_sha
        if repair:
            req["repair"] = True

        cb_keepalive = None
        cb_ptr = None
        captured_errors: list[str] = []
        if validator is not None:
            owner_cls = type(self)
            owner_rev = self._revision

            def _trampoline(
                cand_sid_b: bytes, cand_path_b: bytes, _user_data: Any, err_buf: Any, err_cap: int
            ) -> int:
                cand_sid = cand_sid_b.decode("utf-8", errors="replace") if cand_sid_b else ""
                cand_path = cand_path_b.decode("utf-8", errors="replace") if cand_path_b else ""
                view = owner_cls(
                    cand_sid,
                    cand_path,
                    owner_rev,
                    disk_sha256=None,
                    read_only=True,
                    owns_session=False,
                )
                try:
                    outcome = validator(view)
                except Exception as exc:
                    captured_errors.append(str(exc) or type(exc).__name__)
                else:
                    if outcome is None or outcome is True:
                        return 0
                    if outcome is False:
                        captured_errors.append("Business validation rejected candidate")
                    elif isinstance(outcome, ValidationResult):
                        if outcome.ok:
                            return 0
                        errs = [str(e) for e in outcome.errors]
                        captured_errors.extend(errs or ["Business validation rejected candidate"])
                    elif isinstance(outcome, str):
                        if not outcome:
                            return 0
                        captured_errors.append(outcome)
                    elif isinstance(outcome, Sequence) and not isinstance(outcome, (bytes, bytearray)):
                        items = [str(item) for item in outcome if str(item)]
                        if not items:
                            return 0
                        captured_errors.extend(items)
                    else:
                        captured_errors.append("Business validation rejected candidate")
                finally:
                    view._session_id = None

                msg = "; ".join(captured_errors)
                raw_err = msg.encode("utf-8", errors="replace")
                if err_buf and int(err_cap) > 1:
                    n = min(len(raw_err), int(err_cap) - 1)
                    if n > 0:
                        ctypes.memmove(err_buf, raw_err[:n], n)
                    ctypes.memset(int(err_buf) + n, 0, 1)
                return 1

            cb_keepalive = CANDIDATE_VALIDATOR_CALLBACK(_trampoline)
            cb_ptr = ctypes.cast(cb_keepalive, ctypes.c_void_p)

        resp = cabi().call_json(
            cabi().package_commit_json,
            _encode(json.dumps(req)),
            cb_ptr,
            None,
        )
        del cb_keepalive

        errs = resp.get("errors") or ()
        first_err = errs[0] if errs else {}
        val_raw = resp.get("validation")
        val_obj = ValidationResult(dict(val_raw)) if isinstance(val_raw, Mapping) else None
        committed = bool(resp.get("committed", False))
        if committed and same_target:
            self.path = target
            if resp.get("document_version"):
                self._revision = str(resp["document_version"])
            if resp.get("sha256"):
                self._disk_sha256 = str(resp["sha256"])

        result = CommitResult(
            ok=resp.get("status") == "ok",
            committed=committed,
            verified=bool(resp.get("verified", False)),
            stage=str(resp.get("stage", "")),
            path=str(resp.get("path", target)),
            sha256=str(resp.get("sha256", "")),
            byte_length=int(resp.get("byte_length", 0)),
            conflict=bool(resp.get("conflict", False)),
            retryable=bool(resp.get("retryable", False)),
            error_code=str(first_err.get("code", "")),
            error_message=str(first_err.get("message", "")),
            validation=val_obj,
            business_errors=(
                tuple(captured_errors)
                if captured_errors
                else tuple(str(m) for m in (resp.get("business_errors") or ()))
            ),
        )
        if raise_on_error and not result.ok:
            result.raise_for_status()
        return result

    def set_core_properties(self, **properties: str) -> int:
        """Write ``docProps/core.xml`` fields and return the number of fields provided."""
        self._require_writable("set_core_properties")
        resp = self._apply_package([{"op": "package.op:set_core_properties", "args": dict(properties)}])
        _raise_if_envelope_failed(resp, "set_core_properties")
        return len(properties)

    def get_core_properties(self) -> dict[str, Any]:
        """Read ``docProps/core.xml`` properties as a dictionary."""
        resp = self._apply_package([{"op": "package.op:get_core_properties", "args": {}}])
        _raise_if_envelope_failed(resp, "get_core_properties")
        results = resp.get("results") or []
        if results and isinstance(results[0], Mapping):
            res = results[0].get("result")
            if isinstance(res, Mapping):
                return dict(res)
        return {}

    def list_parts(
        self,
        *,
        prefix: str | None = None,
        content_type_contains: str | None = None,
    ) -> list[dict[str, Any]]:
        """List OPC parts inside the open package (URI, content type, dirty state, size, SHA-256)."""
        args: dict[str, Any] = {}
        if prefix is not None:
            args["prefix"] = str(prefix)
        if content_type_contains is not None:
            args["content_type_contains"] = str(content_type_contains)
        resp = self._apply_package([{"op": "package.op:list_parts", "args": args}])
        _raise_if_envelope_failed(resp, "list_parts")
        results = resp.get("results") or []
        if results and isinstance(results[0], Mapping):
            parts = results[0].get("result", {}).get("parts")
            if isinstance(parts, list):
                return [dict(p) for p in parts if isinstance(p, Mapping)]
        return []

    def read_part_xml(self, part_uri: str, *, max_bytes: int | None = None) -> str:
        """Return the raw XML of one package part as a ``str`` (not a ``dict``).

        The text reflects uncommitted edits. For structured receipts use
        :meth:`Report.results`, which returns a ``list[dict]``.
        """
        args: dict[str, Any] = {"part_uri": str(part_uri)}
        if max_bytes is not None:
            args["max_bytes"] = int(max_bytes)
        resp = self._apply_package([{"op": "package.op:read_part_xml", "args": args}])
        _raise_if_envelope_failed(resp, f"read_part_xml({part_uri})")
        results = resp.get("results") or []
        if results and isinstance(results[0], Mapping):
            return str(results[0].get("result", {}).get("xml", ""))
        return ""

    @classmethod
    def copy(cls: type[_SessionT], source: os.PathLike[str] | str, destination: os.PathLike[str] | str) -> _SessionT:
        """Validate ``source``, copy it to ``destination`` without mutating ``source``, and open the copy."""
        src, dst = _path(os.fspath(source)), _path(os.fspath(destination))
        with cls.open(src, read_only=True):
            pass
        os.makedirs(os.path.dirname(os.path.abspath(dst)), exist_ok=True)
        shutil.copyfile(src, dst)
        return cls.open(dst)

    def write_part_xml(
        self,
        part_uri: str,
        xml: str,
        *,
        expected_sha256: str | None = None,
        allow_opc_metadata: bool = False,
        validate: bool = False,
    ) -> None:
        """Replace an XML package part with preflighted well-formed XML and DOM reload."""
        self._require_writable("write_part_xml")
        args: dict[str, Any] = {
            "part_uri": str(part_uri),
            "xml": str(xml),
            "allow_opc_metadata": bool(allow_opc_metadata),
            "validate": bool(validate),
        }
        if expected_sha256 is not None:
            args["expected_sha256"] = str(expected_sha256)
        kind = 0
        if self._kind_label == "workbook":
            kind = 1
        elif self._kind_label == "deck":
            kind = 2
        report = self._apply_batch({"ops": [{"op": "package.op:write_part_xml", "args": args}]}, kind)
        _raise_if_envelope_failed(report._payload, f"{type(self).__name__}.write_part_xml")
        report.raise_for_status()

    def validate(self, max_errors: int = 50, *, validate_mode: str = "strict") -> ValidationResult:
        """Validate the active package."""
        if validate_mode not in ("strict", "new_only"):
            raise ValueError(f"validate_mode must be 'strict' or 'new_only', got {validate_mode!r}")
        resp = cabi().call_json(
            cabi().package_validate_json,
            _encode(
                json.dumps(
                    {
                        "session_id": self.session_id,
                        "max_errors": int(max_errors),
                        "validate_mode": validate_mode,
                    }
                )
            ),
        )
        _raise_if_envelope_failed(resp, f"{type(self).__name__}.validate")
        return ValidationResult(resp)

    def save_and_validate(
        self,
        *,
        validator: Callable[[Any], Any] | None = None,
        pre_commit: bool = False,
        force: bool = False,
        expected_disk_sha256: str | None = None,
        overwrite: bool = True,
        max_errors: int = 50,
        validate_mode: str = "strict",
        clone_errors: str = "allow_inherited",
    ) -> ValidationResult:
        """Save to :attr:`path` and validate (or stage, validate, and commit atomically)."""
        self._require_writable("save_and_validate")
        if validate_mode not in ("strict", "new_only"):
            raise ValueError(f"validate_mode must be 'strict' or 'new_only', got {validate_mode!r}")
        if clone_errors not in ("allow_inherited", "strict"):
            raise ValueError(f"clone_errors must be 'allow_inherited' or 'strict', got {clone_errors!r}")
        if validator is None and not pre_commit and validate_mode == "strict":
            self.save(force=force, expected_disk_sha256=expected_disk_sha256, overwrite=overwrite)
            return self.validate(max_errors=max_errors)
        cr = self.commit(
            validate=validate_mode,
            clone_errors=clone_errors,
            validator=validator,
            force=force,
            expected_disk_sha256=expected_disk_sha256,
            overwrite=overwrite,
            max_errors=max_errors,
        )
        if cr.conflict or (not cr.ok and cr.stage in ("prepare", "reopen", "replace", "verify")):
            raise CabiError(agent_error_status(cr.error_code), cr.error_message)
        if cr.validation is not None and not cr.validation.ok:
            return cr.validation
        if cr.business_errors:
            return ValidationResult(
                {
                    "valid": False,
                    "errors": [
                        {
                            "severity": "error",
                            "part_uri": "",
                            "path": "business_validation",
                            "message": msg,
                        }
                        for msg in cr.business_errors
                    ],
                }
            )
        return cr.validation if cr.validation is not None else ValidationResult({"valid": True, "errors": []})

    def extract_text(self) -> str:
        resp = cabi().call_json(
            cabi().package_extract_text_json,
            _encode(json.dumps({"session_id": self.session_id})),
        )
        _raise_if_envelope_failed(resp, "extract_text")
        return str(resp.get("text", ""))

    def extract_markdown(self) -> str:
        resp = cabi().call_json(
            cabi().package_extract_markdown_json,
            _encode(json.dumps({"session_id": self.session_id})),
        )
        _raise_if_envelope_failed(resp, "extract_markdown")
        return str(resp.get("markdown", ""))


class Document(SessionBase):
    """A Word document: create, inspect, edit, validate, save."""

    _kind_label = "document"
    _default_author: str | None = None

    @property
    def default_author(self) -> str | None:
        """Revision author used by tracked edits that do not pass ``author=``.

        ``None`` (the default) leaves the engine default (``OpenXML``) in place. The value
        lives on this session object only; it is not written to the document.
        """
        return self._default_author

    @default_author.setter
    def default_author(self, value: str | None) -> None:
        if value is not None and (not isinstance(value, str) or not value):
            raise ValueError("default_author must be a non-empty str or None")
        self._default_author = value

    def _revision_author(self, author: str | None, track_revisions: bool) -> str | None:
        """Resolve the author for one tracked edit; reject an author without tracking."""
        if author is None:
            return self._default_author if track_revisions else None
        if not isinstance(author, str) or not author:
            raise ValueError("author must be a non-empty str")
        if not track_revisions:
            raise ValueError("author requires track_revisions=True")
        return author

    @classmethod
    def create(cls, path: os.PathLike[str] | str) -> "Document":
        """Create a new empty .docx bound to ``path`` (written on :meth:`save`)."""
        target = _path(os.fspath(path))
        resp = cabi().call_json(cabi().package_create_json, _encode(json.dumps({"doc_type": "word"})))
        _raise_if_envelope_failed(resp, f"Document.create({target})")
        return cls(
            str(resp["session_id"]),
            target,
            str(resp.get("document_version", "v1")),
            disk_sha256=str(resp["sha256"]) if resp.get("sha256") else None,
        )

    @classmethod
    def open(
        cls, path: os.PathLike[str] | str, *, read_only: bool = False, repair: bool = False,
    ) -> "Document":
        """Open an existing .docx for reading (optionally strict read-only) or editing."""
        if not isinstance(repair, bool):
            raise TypeError("repair must be a bool")
        if read_only and repair:
            raise CabiError(OPENXML_ERROR_CONFLICT, "Cannot combine read_only=True with repair=True")
        target = _path(os.fspath(path))
        open_req: dict[str, Any] = {"path": target}
        if read_only:
            open_req["mode"] = "read"
        if repair:
            open_req["repair"] = True
        resp = cabi().call_json(cabi().package_open_json, _encode(json.dumps(open_req)))
        _raise_if_envelope_failed(resp, f"Document.open({target})")
        if resp.get("doc_type") != "word":
            cabi().call_json(
                cabi().package_close_json,
                _encode(json.dumps({"session_id": resp["session_id"], "discard_changes": True})),
            )
            raise CabiError(OPENXML_ERROR_INVALID_ARGUMENT, f"Expected a Word package (.docx): {target}")
        return cls(
            str(resp["session_id"]),
            target,
            str(resp.get("document_version", "v1")),
            disk_sha256=str(resp["sha256"]) if resp.get("sha256") else None,
            read_only=read_only,
        )

    # -- inspection --------------------------------------------------------

    def _raw_snapshot(
        self,
        *,
        scope: str | None = None,
        offset: int = 0,
        limit: int = 0,
        cursor: str = "",
        block_range: tuple[str, str] | Mapping[str, str] | None = None,
        max_tokens: int = 0,
        revision_view: str | None = None,
    ) -> dict[str, Any]:
        opts: dict[str, Any] = {}
        if scope is not None:
            opts["scope"] = [scope]
        if cursor:
            opts["cursor"] = cursor
        elif offset > 0:
            opts["cursor"] = f"{self._revision}|{offset}"
        if limit > 0:
            opts["page_size"] = int(limit)
        if block_range is not None:
            if isinstance(block_range, Mapping):
                opts["range"] = dict(block_range)
            else:
                opts["range"] = {"from_block_id": str(block_range[0]), "to_block_id": str(block_range[1])}
        if max_tokens > 0:
            opts["max_tokens"] = int(max_tokens)
        if revision_view is not None:
            opts["revision_view"] = str(revision_view)
        return cabi().call_json(
            cabi().word_snapshot_json,
            _encode(self.session_id),
            _encode(json.dumps(opts)),
        )

    def snapshot_json(
        self,
        *,
        scope: str | None = None,
        offset: int = 0,
        limit: int = 0,
        cursor: str = "",
        block_range: tuple[str, str] | Mapping[str, str] | None = None,
        max_tokens: int = 0,
        revision_view: str | None = None,
    ) -> str:
        return json.dumps(
            self._raw_snapshot(
                scope=scope,
                offset=offset,
                limit=limit,
                cursor=cursor,
                block_range=block_range,
                max_tokens=max_tokens,
                revision_view=revision_view,
            )
        )

    def snapshot(
        self,
        *,
        scope: str | None = None,
        offset: int = 0,
        limit: int = 0,
        cursor: str = "",
        block_range: tuple[str, str] | Mapping[str, str] | None = None,
        max_tokens: int = 0,
        revision_view: str | None = None,
    ) -> list[Unit]:
        raw = self._raw_snapshot(
            scope=scope,
            offset=offset,
            limit=limit,
            cursor=cursor,
            block_range=block_range,
            max_tokens=max_tokens,
            revision_view=revision_view,
        )
        if raw.get("document_revision"):
            self._revision = str(raw["document_revision"])
        return [Unit.from_json(blk) for blk in raw.get("blocks", ())]

    def text(self, *, scope: str | None = None, include_tables: bool = True) -> str:
        lines: list[str] = []
        for unit in self.snapshot(scope=scope):
            if unit.kind == "paragraph":
                lines.append(unit.text)
            elif include_tables and unit.kind == "table":
                for row in unit.metadata.get("table", {}).get("rows", ()):
                    for cell in row.get("cells", ()):
                        for blk in cell.get("blocks", ()):
                            lines.append(str(blk.get("text", "")))
        return "\n".join(lines)

    def paragraphs(self, *, scope: str | None = None) -> list[Unit]:
        return [u for u in self.snapshot(scope=scope) if u.kind == "paragraph"]

    def tables(self) -> list[list[list[str]]]:
        """Body tables as nested lists: tables -> rows -> cells."""
        out: list[list[list[str]]] = []
        for unit in self.snapshot():
            if unit.kind != "table":
                continue
            tbl = unit.metadata.get("table", {})
            rows_out: list[list[str]] = []
            for row in tbl.get("rows", ()):
                cells_out: list[str] = []
                for cell in row.get("cells", ()):
                    txt = " ".join(str(b.get("text", "")) for b in cell.get("blocks", ()))
                    cells_out.append(txt)
                rows_out.append(cells_out)
            out.append(rows_out)
        return out

    def find(self, text: str, *, exact: bool = False, scope: str | None = None) -> list[Unit]:
        return [u for u in self.snapshot(scope=scope) if (u.text == text if exact else text in u.text)]

    def outline(self, *, max_level: int = 0) -> list[OutlineEntry]:
        resp = cabi().call_json(
            cabi().word_outline_json,
            _encode(self.session_id),
            b"{}",
        )
        entries = [
            OutlineEntry(
                level=int(h.get("level", 1)),
                text=str(h.get("text", "")),
                unit_id=str(h.get("id", "")),
                stable_id=str(h.get("id", "")),
            )
            for h in resp.get("headings", ())
        ]
        if max_level > 0:
            return [e for e in entries if e.level <= max_level]
        return entries

    # -- editing -----------------------------------------------------------

    def apply(self, payload: Mapping[str, Any] | str, *, raise_on_error: bool = False) -> Report:
        """Apply one L3 batch. Retry the same request with its original idempotency_key."""
        report = self._apply_batch(payload, 0)
        if raise_on_error:
            report.raise_for_status()
        return report

    def _word_result(self, name: str, args: dict[str, Any], *, version: str = "") -> dict[str, Any]:
        request = {"ops": [{"op": "word.op:" + name, "args": args}], "atomicity": "all_or_nothing"}
        if version:
            request["expected_version"] = version
        return self.apply(request, raise_on_error=True).results()[0]["result"]

    def add_rich_paragraph(self, runs: Sequence[Run], *, style: str = "") -> ParagraphRef:
        """Append formatted runs in one operation and retain their paragraph ID."""
        return self.add_rich_paragraphs([runs], style=style)[0]

    def add_rich_paragraphs(self, paragraphs: Iterable[Sequence[Run]], *, style: str = "") -> list[ParagraphRef]:
        """Append formatted paragraphs atomically and return references in input order.

        Each inner sequence describes one paragraph. All references belong to
        the committed revision, so use them before editing the document again.
        """
        _text(style)
        ops = []
        for runs in paragraphs:
            _sequence(runs)
            if not runs or any(not isinstance(run, Run) for run in runs):
                raise ValueError("Expected one or more Run instances")
            args: dict[str, Any] = {"runs": [run._payload() for run in runs]}
            if style:
                args["style"] = style
            ops.append({"op": "word.op:add_paragraph", "args": args})
        if not ops:
            return []
        report = self.apply({"ops": ops, "atomicity": "all_or_nothing"}, raise_on_error=True)
        return [ParagraphRef(self, row["result"]["created_ids"][0]) for row in report.results()]

    def paragraph(self, index: int) -> ParagraphRef:
        """Resolve a zero-based direct body paragraph, excluding cells and other stories."""
        remaining = _index(index)
        cursor = ""
        while True:
            page = self._raw_snapshot(scope="body", cursor=cursor)
            if page.get("errors"):
                _raise_if_envelope_failed(page, "Document.paragraph")
            for block in page["blocks"]:
                if block.get("type") == "paragraph" and block.get("story") == "body":
                    if remaining == 0:
                        self._revision = page["document_revision"]
                        return ParagraphRef(self, block["id"])
                    remaining -= 1
            cursor = page.get("next_cursor")
            if not cursor:
                raise IndexError(index)

    def table(self, index: int) -> WordTableRef:
        """Resolve a top-level body table by zero-based ordinal."""
        idx = _index(index)
        tables = [u for u in self.snapshot(scope="body") if u.kind == "table"]
        if idx >= len(tables):
            raise IndexError(idx)
        return WordTableRef(self, tables[idx].id)

    def fill_template(self, data: Mapping[str, str], *, strict: bool = True) -> FillResult:
        """Fill body placeholders and tagged controls atomically. Missing keys fail by default."""
        if not isinstance(data, Mapping) or type(strict) is not bool:
            raise TypeError("Expected a mapping and a boolean strict flag")
        values = {_text(k, required=True): _text(v) for k, v in data.items()}
        snapshot = self._raw_snapshot(scope="body", limit=1)
        if snapshot.get("errors"):
            _raise_if_envelope_failed(snapshot, "Document.fill_template")
        version = snapshot["document_revision"]
        controls = tuple(item["tag"] for item in snapshot["content_controls"] if item.get("tag"))
        scan = self.apply({"expected_version": version, "ops": [{"op": "package.op:scan_placeholders", "args": {}}]},
                          raise_on_error=True).results()[0]["result"]
        keys = tuple(item["key"] for item in scan["placeholders"])
        required = set(keys).union(controls)
        missing = required.difference(values)
        if strict and missing:
            raise ValueError(f"Missing template keys: {sorted(missing)}")
        scalars = {k: values[k] for k in dict.fromkeys(keys) if k in values}
        ops = []
        if scalars:
            args = {"data": scalars}
            if strict:
                args["expected_count"] = len(keys)
            ops.append({"op": "word.op:fill_template", "args": args})
        tags = Counter(tag for tag in controls if tag in values)
        for tag, count in tags.items():
            ops.append({"op": "word.op:fill_content_control",
                        "args": {"tag": tag, "value": values[tag], "expected_count": count}})
        filled = set()
        replacements = updated = 0
        if ops:
            rows = self.apply({"atomicity": "all_or_nothing", "expected_version": version, "ops": ops},
                              raise_on_error=True).results()
            if scalars:
                result = rows.pop(0)["result"]
                replacements = result["total_replacements"]
                filled.update(result["filled_keys"])
            for tag, row in zip(tags, rows, strict=True):
                updated += row["result"]["updated_count"]
                filled.add(tag)
        return FillResult(keys, controls, tuple(sorted(filled)), tuple(sorted(required - filled)),
                          tuple(sorted(values.keys() - required)), replacements, updated)

    def _review(self, action: str, ids: Sequence[str]) -> int:
        _sequence(ids)
        selected = [_text(i, required=True) for i in ids]
        if self.closed:
            raise HandleClosed("Document is closed")
        if not selected:
            return 0
        if len(set(selected)) != len(selected):
            raise ValueError("Duplicate revision IDs")
        return self._word_result("manage_revisions", {"action": action, "revision_ids": selected},
                                 version=self.revision)["processed_count"]

    def accept_revisions(self, *, ids: Sequence[str]) -> int:
        """Accept exactly the named revisions. An empty sequence leaves the document unchanged."""
        return self._review("accept_selected", ids)

    def reject_revisions(self, *, ids: Sequence[str]) -> int:
        """Reject exactly the named revisions in one transaction."""
        return self._review("reject_selected", ids)

    def _set_header_footer(
        self,
        slot: str,
        text: str = "",
        *,
        page_number: bool = False,
        total_pages: bool = False,
        kind: str = "default",
        section: int | None = None,
        different_first_page: bool | None = None,
    ) -> None:
        if type(page_number) is not bool:
            raise TypeError("Expected a boolean page_number")
        if type(total_pages) is not bool:
            raise TypeError("Expected a boolean total_pages")
        if kind not in ("default", "first", "even"):
            raise ValueError(f"kind must be 'default', 'first', or 'even', got {kind!r}")
        if different_first_page is not None and type(different_first_page) is not bool:
            raise TypeError("Expected a boolean different_first_page")
        payload: dict[str, Any] = {
            "text": _text(text),
            "page_number": page_number,
            "total_pages": total_pages,
        }
        args: dict[str, Any] = {"kind": kind, "clear_existing": True, slot: payload}
        if section is not None:
            args["section_index"] = _index(section)
        if different_first_page is not None:
            args["different_first_page"] = different_first_page
        self._word_result("set_header_footer", args)

    def set_header(
        self,
        text: str = "",
        *,
        page_number: bool = False,
        total_pages: bool = False,
        kind: str = "default",
        section: int | None = None,
        different_first_page: bool | None = None,
    ) -> None:
        """Configure one header with optional native PAGE/NUMPAGES fields."""
        self._set_header_footer(
            "header",
            text,
            page_number=page_number,
            total_pages=total_pages,
            kind=kind,
            section=section,
            different_first_page=different_first_page,
        )

    def set_footer(
        self,
        text: str = "",
        *,
        page_number: bool = False,
        total_pages: bool = False,
        kind: str = "default",
        section: int | None = None,
        different_first_page: bool | None = None,
    ) -> None:
        """Configure one footer with optional native PAGE/NUMPAGES fields."""
        self._set_header_footer(
            "footer",
            text,
            page_number=page_number,
            total_pages=total_pages,
            kind=kind,
            section=section,
            different_first_page=different_first_page,
        )

    def replace_bookmark(self, name: str, text: str) -> None:
        """Replace the contents of one complete, unambiguous bookmark."""
        _text(name, required=True)
        _text(text)
        matches = [b for b in self.bookmarks() if b["name"] == name]
        if len(matches) != 1 or not matches[0]["writeable"]:
            raise ValueError("Expected one writable bookmark with this name")
        self._word_result("replace_bookmark_text", {"name": name, "text": text}, version=self.revision)

    def add_page_break(self) -> None:
        """Append one native Word page break before the trailing section properties."""
        self._word_result("add_page_break", {"kind": "page"})

    def set_paragraph_text(
        self,
        unit_id: str | Unit,
        text: str,
        *,
        expected_version: str = "",
        expected_content_hash: str = "",
        track_revisions: bool = False,
        author: str | None = None,
    ) -> None:
        if not isinstance(expected_content_hash, str):
            raise TypeError(f"expected_content_hash must be a str, got {type(expected_content_hash).__name__}")
        revision_author = self._revision_author(author, track_revisions)
        bid = unit_id.id if isinstance(unit_id, Unit) else str(unit_id)
        args: dict[str, Any] = {"block_id": bid, "text": text}
        if track_revisions:
            args["track_revisions"] = True
            if revision_author is not None:
                args["author"] = revision_author
        if expected_content_hash:
            args["expected_content_hash"] = expected_content_hash
        req: dict[str, Any] = {"protocol_version": "2.0", "ops": [{"op": "word.op:set_text", "args": args}]}
        if expected_version:
            req["expected_version"] = expected_version
        report = self.apply(req)
        _raise_if_envelope_failed(report._payload, "Document.set_paragraph_text")
        if expected_content_hash and not report.ok:
            for row in report.results():
                if row.get("error_code") == "E_STALE":
                    msg = str(row.get("error_message") or "Paragraph content hash is stale")
                    raise CabiError(agent_error_status("E_STALE"), f"Document.set_paragraph_text: {msg}")
        report.raise_for_status()

    def replace_text(
        self,
        old: str,
        new: str,
        *,
        occurrence: int | None = None,
        match_case: bool = True,
        track_revisions: bool = False,
        author: str | None = None,
    ) -> int:
        """Replace all editable matches or one 1-based occurrence in body/table order.

        An absent bulk match returns zero. A rejected target raises CabiError.
        When ``track_revisions=True``, emits ``<w:del>``/``<w:ins>`` tracked revisions
        with UTC timestamps and enables ``w:trackRevisions`` (zero-match bulk
        replacements do not touch document settings). ``author`` names the revision author
        (requires ``track_revisions=True``); without it the session :attr:`default_author`, then
        ``OpenXML``, is used.
        """
        revision_author = self._revision_author(author, track_revisions)
        args: dict[str, Any] = {"new": new, "match_case": match_case}
        if occurrence is None:
            args["old"] = old
        else:
            args["text_occurrence"] = {"text": old, "occurrence": occurrence}
        if track_revisions:
            args["track_revisions"] = True
            if revision_author is not None:
                args["author"] = revision_author
        report = self.apply({"ops": [{"op": "word.op:replace_text", "args": args}]})
        _raise_if_envelope_failed(report._payload, "Document.replace_text")
        report.raise_for_status()
        return int(report.results()[0]["result"]["replaced_count"])

    def delete_paragraph(
        self, unit_id: str | Unit, *, track_revisions: bool = False, author: str | None = None
    ) -> None:
        revision_author = self._revision_author(author, track_revisions)
        bid = unit_id.id if isinstance(unit_id, Unit) else str(unit_id)
        args: dict[str, Any] = {"block_id": bid}
        if track_revisions:
            args["track_revisions"] = True
            if revision_author is not None:
                args["author"] = revision_author
        self._word_result("delete_block", args)

    def insert_paragraph(
        self,
        text: str,
        *,
        after: str | Unit | None = None,
        before: str | Unit | None = None,
        style: str = "",
        track_revisions: bool = False,
        author: str | None = None,
    ) -> ParagraphRef:
        if after is not None and before is not None:
            raise ValueError("pass either after= or before=, not both")
        revision_author = self._revision_author(author, track_revisions)
        args: dict[str, Any] = {"text": text}
        anchor = after if after is not None else before
        if anchor is not None:
            bid = anchor.id if isinstance(anchor, Unit) else str(anchor)
            args["anchor"] = bid
            args["position"] = "before" if before is not None else "after"
        if style:
            args["style"] = style
        if track_revisions:
            args["track_revisions"] = True
            if revision_author is not None:
                args["author"] = revision_author
        result = self._word_result("add_paragraph", args)
        return ParagraphRef(self, result["created_ids"][0])

    def add_paragraph(self, text: str, *, style: str = "") -> ParagraphRef:
        args: dict[str, Any] = {"text": text}
        if style:
            args["style"] = style
        result = self._word_result("add_paragraph", args)
        return ParagraphRef(self, result["created_ids"][0])

    def add_paragraphs(self, texts: Iterable[str], *, style: str = "") -> None:
        """Append many paragraphs in chunked L3 batches (<= 1,500 ops per batch)."""
        ops: list[dict[str, Any]] = []
        for text in texts:
            args: dict[str, Any] = {"text": str(text)}
            if style:
                args["style"] = style
            ops.append({"op": "word.op:add_paragraph", "args": args})
        if not ops:
            return None
        chunk_size = 1500
        for i in range(0, len(ops), chunk_size):
            self.apply({"ops": ops[i : i + chunk_size]}, raise_on_error=True)

    def add_heading(self, text: str, level: int = 1) -> None:
        self._word_result("add_heading", {"text": text, "level": level})

    def add_table(self, rows: Sequence[Sequence[Any]], *, header: bool = True) -> WordTableRef:
        result = self._word_result(
            "add_table",
            {"data": [[str(c) for c in row] for row in rows], "header_row": header},
        )
        return WordTableRef(self, result["created_ids"][0])

    def add_list(self, items: Iterable[str], *, numbered: bool = False) -> None:
        self._word_result(
            "add_list",
            {"kind": "numbered" if numbered else "bullet", "items": [str(i) for i in items]},
        )

    def add_image(
        self,
        path: os.PathLike[str] | str,
        *,
        width: Length | int | None = None,
        height: Length | int | None = None,
        fallback_path: os.PathLike[str] | str | None = None,
        svg_path: os.PathLike[str] | str | None = None,
    ) -> None:
        if fallback_path is not None and svg_path is not None:
            raise ValueError("Specify either fallback_path or svg_path, not both")
        args: dict[str, Any] = {"source": {"path": os.fspath(path)}}
        if fallback_path is not None:
            args["fallback_source"] = {"path": os.fspath(fallback_path)}
        if svg_path is not None:
            args["svg_source"] = {"path": os.fspath(svg_path)}
        for key, value in (("width_pt", width), ("height_pt", height)):
            if value is None:
                continue
            if isinstance(value, bool) or not isinstance(value, (int, Length)) or int(value) < 0:
                raise ValueError("Image dimensions must be non-negative Length or integer EMU")
            if int(value):
                args[key] = int(value) / 12700
        self._word_result("add_image", args)

    # -- revisions ---------------------------------------------------------

    def set_revisions(self, enabled: bool = True) -> None:
        self._word_result("set_track_revisions", {"enabled": enabled})

    def revisions(self) -> list[dict[str, Any]]:
        return list(self._raw_snapshot().get("revisions", ()))

    # -- deep style, numbering, layout & object inspection -----------------

    def _inspect_word_op(self, op_name: str, args: Mapping[str, Any], caller: str) -> dict[str, Any]:
        report = self.apply({"ops": [{"op": op_name, "args": dict(args)}]})
        _raise_if_envelope_failed(report._payload, caller)
        return dict(report.results()[0]["result"])

    def inspect_styles(
        self,
        *,
        style_id: str | None = None,
        kind: str | None = None,
        resolve: str = "effective",
        include_defaults: bool = True,
    ) -> dict[str, Any]:
        """Inspect Word style catalog, docDefaults, inheritance chains, and theme fonts/colors."""
        if resolve not in ("effective", "direct"):
            raise ValueError(f"resolve must be 'effective' or 'direct', got {resolve!r}")
        args: dict[str, Any] = {"scope": "catalog", "resolve": resolve, "include_defaults": bool(include_defaults)}
        if style_id is not None:
            args["style_id"] = str(style_id)
        if kind is not None:
            args["kind"] = str(kind)
        return self._inspect_word_op("word.op:inspect_styles", args, "Document.inspect_styles")

    def inspect_block_format(
        self,
        target: str | Unit,
        *,
        resolve: str = "effective",
        include_runs: bool = True,
    ) -> dict[str, Any]:
        """Inspect effective or direct paragraph and run formatting for one paragraph block."""
        if resolve not in ("effective", "direct"):
            raise ValueError(f"resolve must be 'effective' or 'direct', got {resolve!r}")
        bid = target.id if isinstance(target, Unit) else str(target)
        res = self._inspect_word_op(
            "word.op:inspect_styles",
            {"scope": "blocks", "block_id": bid, "resolve": resolve, "include_runs": bool(include_runs)},
            "Document.inspect_block_format",
        )
        items = res.get("block_styles") or []
        return dict(items[0]) if items else {}

    def inspect_runs(self, target: str | Unit, *, resolve: str = "effective") -> list[dict[str, Any]]:
        """Inspect resolved runs inside a paragraph block (effective inheritance or direct)."""
        fmt = self.inspect_block_format(target, resolve=resolve, include_runs=True)
        return [dict(r) for r in (fmt.get("runs") or ())]

    def inspect_layout(
        self,
        *,
        section: int | None = None,
        include_headers_footers: bool = True,
        include_theme: bool = True,
    ) -> dict[str, Any]:
        """Inspect sections, page size, 7 margins, columns, borders, docGrid, headers/footers, and settings."""
        args: dict[str, Any] = {
            "include_headers_footers": bool(include_headers_footers),
            "include_theme": bool(include_theme),
        }
        if section is not None:
            args["section"] = int(section)
        return self._inspect_word_op("word.op:inspect_layout", args, "Document.inspect_layout")

    def sections(self, *, include_headers_footers: bool = True) -> list[dict[str, Any]]:
        """Return section layout descriptors for all document sections."""
        return [
            dict(s)
            for s in (
                self.inspect_layout(include_headers_footers=include_headers_footers, include_theme=False).get("sections")
                or ()
            )
        ]

    def inspect_theme(self) -> dict[str, Any]:
        """Return document theme palette and major/minor fonts, or {} if absent."""
        return dict(self.inspect_layout(include_headers_footers=False, include_theme=True).get("theme") or {})

    def inspect_numbering(
        self,
        *,
        block_id: str | Unit | None = None,
        include_definitions: bool = True,
        include_paragraphs: bool = True,
    ) -> dict[str, Any]:
        """Inspect numbering definitions (abstractNum/num instances) and resolved paragraph labels."""
        args: dict[str, Any] = {
            "include_definitions": bool(include_definitions),
            "include_paragraphs": bool(include_paragraphs),
        }
        if block_id is not None:
            args["block_id"] = block_id.id if isinstance(block_id, Unit) else str(block_id)
        return self._inspect_word_op("word.op:inspect_numbering", args, "Document.inspect_numbering")

    def set_numbering(
        self,
        target: str | Unit | Sequence[str | Unit],
        *,
        num_id: int | None = None,
        ilvl: int | None = None,
        suppress_numbering: bool = False,
        restart_at: int | None = None,
        expected_content_hash: str | None = None,
    ) -> None:
        """Attach, exit (num_id=0 / suppress_numbering=True), or restart numbering on target paragraph(s)."""
        args: dict[str, Any] = {}
        if isinstance(target, (str, Unit)):
            args["block_id"] = target.id if isinstance(target, Unit) else str(target)
        else:
            args["block_ids"] = [t.id if isinstance(t, Unit) else str(t) for t in target]
        if num_id is not None:
            args["num_id"] = int(num_id)
        if ilvl is not None:
            args["ilvl"] = int(ilvl)
        if suppress_numbering:
            args["suppress_numbering"] = True
        if restart_at is not None:
            args["restart_at"] = int(restart_at)
        if expected_content_hash is not None:
            args["expected_content_hash"] = str(expected_content_hash)
        self._word_result("set_paragraph_numbering", args)

    def restart_list(
        self,
        target: str | Unit | Sequence[str | Unit],
        *,
        start_at: int = 1,
        ilvl: int | None = None,
        num_id: int | None = None,
    ) -> None:
        """Restart numbering at ``start_at`` via cloned <w:num> startOverride without disturbing prior items."""
        self.set_numbering(target, num_id=num_id, ilvl=ilvl, restart_at=start_at)

    def inspect_table(self, table: int | str | None = None) -> dict[str, Any]:
        """Inspect detailed Word table geometry, styles, borders, shading, spans, and cell paragraphs."""
        args: dict[str, Any] = {}
        if isinstance(table, int) and not isinstance(table, bool):
            if table < 0:
                raise IndexError(table)
            args["table_id"] = f"T{table + 1}"
        elif isinstance(table, str):
            args["table_id"] = table
        elif table is not None:
            raise TypeError(f"table must be int, str, or None, got {type(table).__name__}")
        else:
            args["table_id"] = "t:1"
        return self._inspect_word_op("word.op:inspect_table", args, "Document.inspect_table")

    def comments(self) -> list[dict[str, Any]]:
        """List all comments and replies in the document."""
        res = self._inspect_word_op("word.op:manage_comments", {"action": "list"}, "Document.comments")
        return [dict(c) for c in (res.get("comments") or ())]

    def bookmarks(self, *, scope: str | None = None) -> list[dict[str, Any]]:
        """List bookmarks and writability/span metadata across body or specified story scope."""
        args: dict[str, Any] = {}
        if scope is not None:
            args["scope"] = str(scope)
        res = self._inspect_word_op("word.op:list_bookmarks", args, "Document.bookmarks")
        return [dict(b) for b in (res.get("bookmarks") or ())]

    def hyperlinks(self) -> list[dict[str, Any]]:
        """List external URLs and internal bookmark hyperlinks in the document body."""
        res = self._inspect_word_op("word.op:manage_hyperlinks", {"action": "list"}, "Document.hyperlinks")
        return [dict(h) for h in (res.get("hyperlinks") or ())]

    def images(self) -> list[dict[str, Any]]:
        """List embedded images with relationship IDs, dimensions, alt text, and locations."""
        res = self._inspect_word_op("word.op:extract_images", {"action": "list"}, "Document.images")
        return [dict(im) for im in (res.get("images") or ())]

    def fields(
        self,
        block_id: str | Unit | None = None,
        *,
        field_type: str | None = None,
    ) -> list[dict[str, Any]]:
        """List complex and simple fields across body/table paragraphs or a single target paragraph."""
        args: dict[str, Any] = {}
        if block_id is not None:
            args["block_id"] = block_id.id if isinstance(block_id, Unit) else str(block_id)
        if field_type is not None:
            args["field_type"] = str(field_type)
        res = self._inspect_word_op("word.op:list_fields", args, "Document.fields")
        return [dict(f) for f in (res.get("fields") or ())]

    def move_field(
        self,
        field_id: str,
        target: str | Unit,
        *,
        position: str = "end",
        anchor_text: str | None = None,
        occurrence: int | None = None,
    ) -> None:
        """Move a complex or simple field to a new location while preserving runs and fldChar structure."""
        tgt_bid = target.id if isinstance(target, Unit) else str(target)
        args: dict[str, Any] = {"field_id": str(field_id), "block_id": tgt_bid, "position": str(position)}
        if anchor_text is not None:
            args["anchor_text"] = str(anchor_text)
        if occurrence is not None:
            args["occurrence"] = int(occurrence)
        self._word_result("move_field", args)

    def update_field(
        self,
        field_id: str,
        *,
        target_bookmark: str | None = None,
        switches: Sequence[str] | None = None,
        instruction: str | None = None,
        cached_text: str | None = None,
        extract_trailing_text: str | None = None,
    ) -> None:
        """Update field instruction/bookmark/cached display text in place or extract trailing text."""
        args: dict[str, Any] = {"field_id": str(field_id)}
        if target_bookmark is not None:
            args["target_bookmark"] = str(target_bookmark)
        if switches is not None:
            args["switches"] = [str(s) for s in switches]
        if instruction is not None:
            args["instruction"] = str(instruction)
        if cached_text is not None:
            args["cached_text"] = str(cached_text)
        if extract_trailing_text is not None:
            args["extract_trailing_text"] = str(extract_trailing_text)
        self._word_result("update_field", args)

    def validate_references(self, *, check_stale_labels: bool = False) -> dict[str, Any]:
        """Validate Word cross-references, bookmarks, cached errors, and optional stale numbering labels."""
        return self._inspect_word_op(
            "word.op:validate_references",
            {"check_stale_labels": bool(check_stale_labels)},
            "Document.validate_references",
        )

    def split_paragraph(
        self,
        target: str | Unit,
        *,
        break_index: int = 0,
        bookmark_split_policy: str = "keep_span",
        second_style: str | None = None,
        second_paragraph_format: Mapping[str, Any] | None = None,
        second_prepend_runs: Sequence[Mapping[str, Any]] | None = None,
        expected_content_hash: str | None = None,
    ) -> None:
        """Split a paragraph at a <w:br/> break while preserving fields, comments, and bookmarks."""
        bid = target.id if isinstance(target, Unit) else str(target)
        args: dict[str, Any] = {
            "block_id": bid,
            "break_index": int(break_index),
            "bookmark_split_policy": str(bookmark_split_policy),
        }
        if second_style is not None:
            args["second_style"] = str(second_style)
        if second_paragraph_format is not None:
            args["second_paragraph_format"] = dict(second_paragraph_format)
        if second_prepend_runs is not None:
            args["second_prepend_runs"] = [dict(r) for r in second_prepend_runs]
        if expected_content_hash is not None:
            args["expected_content_hash"] = str(expected_content_hash)
        self._word_result("split_paragraph", args)

    def table_paragraphs(self, table: int | str) -> list[Unit]:
        """Return all table cell paragraph Unit objects in row-major order for a table index or table_id."""
        tbl_units = [u for u in self.snapshot() if u.kind == "table"]
        chosen: Unit | None = None
        if isinstance(table, int) and not isinstance(table, bool):
            if table < 0 or table >= len(tbl_units):
                raise IndexError(f"Table index {table} out of range (0..{max(0, len(tbl_units) - 1)})")
            chosen = tbl_units[table]
        elif isinstance(table, str):
            for u in tbl_units:
                if u.id == table:
                    chosen = u
                    break
            if chosen is None:
                info = self.table_info(table)
                bid = str(info.get("block_id", ""))
                for u in tbl_units:
                    if u.id == bid:
                        chosen = u
                        break
            if chosen is None:
                raise KeyError(f"Table not found: {table!r}")
        else:
            raise TypeError(f"table must be int or str, got {type(table).__name__}")
        tbl_meta = chosen.metadata.get("table") or {}
        rows = tbl_meta.get("rows") or ()
        out: list[Unit] = []
        for r_idx, row in enumerate(rows):
            for c_idx, _ in enumerate(row.get("cells") or ()):
                out.extend(chosen.cell_blocks(r_idx, c_idx))
        return out

    def __repr__(self) -> str:
        if self.closed:
            return "<openxml.Document (closed)>"
        return f"<openxml.Document path={self.path!r}>"
