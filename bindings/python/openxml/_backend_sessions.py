"""Blank document packages, open, save, validation and optimistic commit."""

from __future__ import annotations

import ctypes
import io
import os
from pathlib import Path
import tempfile
import time
from typing import Any
import uuid
import zipfile

from ._abi import OpenXmlError
from ._native import NativeDocument
from ._backend_support import (
    _sha256_bytes,
    _err_envelope,
    _decode_payload,
    _map_abi_error,
    _SessionState,
)


def _blank_docx() -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr(
            "[Content_Types].xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Default Extension="xml" ContentType="application/xml"/>'
            '<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>'
            '<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>'
            "</Types>",
        )
        zf.writestr(
            "_rels/.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>'
            "</Relationships>",
        )
        zf.writestr(
            "word/_rels/document.xml.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>'
            "</Relationships>",
        )
        zf.writestr(
            "word/styles.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">'
            '<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>'
            '<w:style w:type="paragraph" w:styleId="Heading1"><w:name w:val="heading 1"/><w:basedOn w:val="Normal"/><w:pPr><w:outlineLvl w:val="0"/></w:pPr></w:style>'
            '<w:style w:type="paragraph" w:styleId="Heading2"><w:name w:val="heading 2"/><w:basedOn w:val="Normal"/><w:pPr><w:outlineLvl w:val="1"/></w:pPr></w:style>'
            '<w:style w:type="paragraph" w:styleId="Heading3"><w:name w:val="heading 3"/><w:basedOn w:val="Normal"/><w:pPr><w:outlineLvl w:val="2"/></w:pPr></w:style>'
            "</w:styles>",
        )
        zf.writestr(
            "word/document.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
            'xmlns:w14="http://schemas.microsoft.com/office/word/2010/wordml" '
            'xmlns:wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing" '
            'xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
            'xmlns:pic="http://schemas.openxmlformats.org/drawingml/2006/picture">'
            "<w:body><w:sectPr/></w:body>"
            "</w:document>",
        )
    return buf.getvalue()


def _blank_xlsx() -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr(
            "[Content_Types].xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Default Extension="xml" ContentType="application/xml"/>'
            '<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>'
            '<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
            '<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>'
            "</Types>",
        )
        zf.writestr(
            "_rels/.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>'
            "</Relationships>",
        )
        zf.writestr(
            "xl/_rels/workbook.xml.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>'
            '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>'
            "</Relationships>",
        )
        zf.writestr(
            "xl/styles.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">'
            '<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>'
            '<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>'
            '<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>'
            '<cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>'
            '<cellXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/></cellXfs>'
            "</styleSheet>",
        )
        zf.writestr(
            "xl/workbook.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">'
            '<sheets><sheet name="Sheet1" sheetId="1" r:id="rId1"/></sheets>'
            "</workbook>",
        )
        zf.writestr(
            "xl/worksheets/sheet1.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">'
            "<sheetData/></worksheet>",
        )
    return buf.getvalue()


def _blank_pptx() -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr(
            "[Content_Types].xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Default Extension="xml" ContentType="application/xml"/>'
            '<Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>'
            '<Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>'
            '<Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>'
            '<Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/>'
            '<Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>'
            "</Types>",
        )
        zf.writestr(
            "_rels/.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/>'
            "</Relationships>",
        )
        zf.writestr(
            "ppt/_rels/presentation.xml.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/>'
            '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/>'
            '<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="theme/theme1.xml"/>'
            "</Relationships>",
        )
        zf.writestr(
            "ppt/presentation.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
            'xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">'
            '<p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/></p:sldMasterIdLst>'
            '<p:sldIdLst><p:sldId id="256" r:id="rId2"/></p:sldIdLst>'
            '<p:sldSz cx="12192000" cy="6858000"/>'
            '<p:notesSz cx="6858000" cy="9144000"/>'
            "</p:presentation>",
        )
        zf.writestr(
            "ppt/slideMasters/_rels/slideMaster1.xml.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>'
            '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme1.xml"/>'
            "</Relationships>",
        )
        zf.writestr(
            "ppt/slideMasters/slideMaster1.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<p:sldMaster xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
            'xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">'
            '<p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>'
            "<p:grpSpPr/></p:spTree></p:cSld>"
            '<p:clrMap bg1="lt1" tx1="dk1" bg2="lt2" tx2="dk2" accent1="accent1" accent2="accent2" '
            'accent3="accent3" accent4="accent4" accent5="accent5" accent6="accent6" hlink="hlink" folHlink="folHlink"/>'
            '<p:sldLayoutIdLst><p:sldLayoutId id="2147483649" r:id="rId1"/></p:sldLayoutIdLst>'
            "</p:sldMaster>",
        )
        zf.writestr(
            "ppt/slideLayouts/_rels/slideLayout1.xml.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster1.xml"/>'
            "</Relationships>",
        )
        zf.writestr(
            "ppt/slideLayouts/slideLayout1.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
            'xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank">'
            '<p:cSld name="Blank"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>'
            "<p:grpSpPr/></p:spTree></p:cSld></p:sldLayout>",
        )
        zf.writestr(
            "ppt/slides/_rels/slide1.xml.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>'
            "</Relationships>",
        )
        zf.writestr(
            "ppt/slides/slide1.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
            'xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">'
            '<p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>'
            "<p:grpSpPr/></p:spTree></p:cSld></p:sld>",
        )
        zf.writestr(
            "ppt/theme/theme1.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<a:theme xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" name="Office Theme">'
            '<a:themeElements><a:clrScheme name="Office">'
            '<a:dk1><a:srgbClr val="000000"/></a:dk1><a:lt1><a:srgbClr val="FFFFFF"/></a:lt1>'
            '<a:dk2><a:srgbClr val="44546A"/></a:dk2><a:lt2><a:srgbClr val="E7E6E6"/></a:lt2>'
            '<a:accent1><a:srgbClr val="4472C4"/></a:accent1><a:accent2><a:srgbClr val="ED7D31"/></a:accent2>'
            '<a:accent3><a:srgbClr val="A5A5A5"/></a:accent3><a:accent4><a:srgbClr val="FFC000"/></a:accent4>'
            '<a:accent5><a:srgbClr val="5B9BD5"/></a:accent5><a:accent6><a:srgbClr val="70AD47"/></a:accent6>'
            '<a:hlink><a:srgbClr val="0563C1"/></a:hlink><a:folHlink><a:srgbClr val="954F72"/></a:folHlink>'
            "</a:clrScheme>"
            "<a:fontScheme name=\"Office\"><a:majorFont><a:latin typeface=\"Calibri Light\"/><a:ea typeface=\"\"/><a:cs typeface=\"\"/></a:majorFont>"
            "<a:minorFont><a:latin typeface=\"Calibri\"/><a:ea typeface=\"\"/><a:cs typeface=\"\"/></a:minorFont></a:fontScheme>"
            '<a:fmtScheme name="Office"><a:fillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill>'
            '<a:solidFill><a:schemeClr val="phClr"/></a:solidFill>'
            '<a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:fillStyleLst>'
            '<a:lnStyleLst><a:ln w="6350"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln>'
            '<a:ln w="12700"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln>'
            '<a:ln w="19050"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln></a:lnStyleLst>'
            '<a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle>'
            '<a:effectStyle><a:effectLst/></a:effectStyle>'
            '<a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst>'
            '<a:bgFillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill>'
            '<a:solidFill><a:schemeClr val="phClr"/></a:solidFill>'
            '<a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:bgFillStyleLst>'
            "</a:fmtScheme></a:themeElements></a:theme>",
        )
    return buf.getvalue()


def _detect_doc_type(path: str | Path, raw: bytes) -> str:
    ext = Path(path).suffix.lower()
    if ext == ".docx":
        return "word"
    if ext == ".xlsx":
        return "sheet"
    if ext == ".pptx":
        return "deck"
    try:
        with zipfile.ZipFile(io.BytesIO(raw)) as zf:
            names = set(zf.namelist())
            if "word/document.xml" in names:
                return "word"
            if "xl/workbook.xml" in names:
                return "sheet"
            if "ppt/presentation.xml" in names:
                return "deck"
    except Exception:
        pass
    return ""


class _SessionOperations:
    # ------------------------------------------------------------------
    # Package create / open / close
    # ------------------------------------------------------------------
    def package_create(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        doc_type = str(req.get("doc_type", "word")).lower()
        if doc_type == "word":
            raw = _blank_docx()
        elif doc_type == "sheet":
            raw = _blank_xlsx()
        elif doc_type == "deck":
            raw = _blank_pptx()
        else:
            return _err_envelope("E_UNSUPPORTED_FORMAT", f"Unsupported doc_type: {doc_type}")
        with self._lock:
            try:
                doc = self.env.open_zip(raw)
            except OpenXmlError as exc:
                ag, msg = _map_abi_error(exc.code, exc.detail)
                return _err_envelope(ag, msg)
            sid = uuid.uuid4().hex
            st = _SessionState(session_id=sid, doc_type=doc_type, doc=doc)
            if doc_type == "deck":
                st.deck_cached_rev = doc.revision
                st.deck_slide_ids = [256]
                st.deck_slide_index_by_id = {256: 0}
                st.deck_shape_ids_by_slide = {256: []}
            self._sessions[sid] = st
            return {"status": "ok", "session_id": sid, "doc_type": doc_type, "document_version": st.version()}

    def package_open(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        raw_path = str(req.get("path", "")).strip()
        if not raw_path:
            return _err_envelope("E_SCHEMA", "path is required")
        path = Path(raw_path)
        if not path.is_file():
            return _err_envelope("E_IO", f"File not found: {raw_path}")
        try:
            data = path.read_bytes()
        except OSError as exc:
            return _err_envelope("E_IO", f"Cannot read {raw_path}: {exc}")
        detected = _detect_doc_type(path, data)
        expected = str(req.get("doc_type", "")).lower()
        if not detected:
            return _err_envelope("E_CORRUPT_PACKAGE", f"Not a valid OOXML package: {raw_path}")
        if expected and detected != expected:
            return _err_envelope("E_UNSUPPORTED_FORMAT", f"Expected {expected}, got {detected}: {raw_path}")
        read_only = bool(req.get("read_only", False)) or str(req.get("mode", "")).lower() == "read"
        with self._lock:
            try:
                doc = self.env.open_zip(data)
                if read_only:
                    doc.restrict_writes()
            except OpenXmlError as exc:
                ag, msg = _map_abi_error(exc.code, f"{raw_path}: {exc.detail}")
                return _err_envelope(ag, msg)
            sid = uuid.uuid4().hex
            st = _SessionState(
                session_id=sid,
                doc_type=detected,
                doc=doc,
                path=str(path),
                disk_sha256=_sha256_bytes(data),
                read_only=read_only,
            )
            self._sessions[sid] = st
            return {
                "status": "ok",
                "session_id": sid,
                "doc_type": detected,
                "document_version": st.version(),
                "sha256": st.disk_sha256,
                "disk_sha256": st.disk_sha256,
            }

    def package_close(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        sid = str(req.get("session_id", ""))
        with self._lock:
            st = self._sessions.pop(sid, None)
            if st is not None:
                st.doc.close()
        return {"status": "ok"}

    # ------------------------------------------------------------------
    # Save / Validate / Commit (with optimistic concurrency & exclusive tmp)
    # ------------------------------------------------------------------
    def _acquire_publish_lock(self, target: Path):
        key = _sha256_bytes(str(target.resolve()).lower().encode("utf-8"))[:24]
        lock_path = Path(tempfile.gettempdir()) / f"openxml_pub_{key}.lock"
        fd = os.open(str(lock_path), os.O_CREAT | os.O_RDWR | getattr(os, "O_BINARY", 0), 0o666)
        if os.name == "nt":
            import msvcrt

            deadline = time.monotonic() + 10.0
            while True:
                try:
                    os.lseek(fd, 0, os.SEEK_SET)
                    msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
                    break
                except OSError:
                    if time.monotonic() >= deadline:
                        os.close(fd)
                        raise PermissionError(f"Timed out waiting for publish lock on {target}")
                    time.sleep(0.005)
        else:
            import fcntl

            fcntl.flock(fd, fcntl.LOCK_EX)
        return fd

    def _release_publish_lock(self, fd: int) -> None:
        try:
            if os.name == "nt":
                import msvcrt

                os.lseek(fd, 0, os.SEEK_SET)
                msvcrt.locking(fd, msvcrt.LK_UNLCK, 1)
            else:
                import fcntl

                fcntl.flock(fd, fcntl.LOCK_UN)
        finally:
            os.close(fd)

    def _atomic_write(
        self,
        target: Path,
        data: bytes,
        *,
        expected_sha: str | None = None,
        force: bool = False,
    ) -> tuple[bool, str, str]:
        target.parent.mkdir(parents=True, exist_ok=True)
        tmp = target.parent / f".{target.name}.{uuid.uuid4().hex[:8]}.tmp"
        lock_fd: int | None = None
        try:
            flags = os.O_CREAT | os.O_EXCL | os.O_WRONLY | getattr(os, "O_BINARY", 0)
            fd = os.open(str(tmp), flags, 0o666)
            try:
                view = memoryview(data)
                written = 0
                while written < len(data):
                    n = os.write(fd, view[written:])
                    if n <= 0:
                        raise OSError("short write")
                    written += n
            finally:
                os.close(fd)
            check_conflict = bool(expected_sha) and not force
            if check_conflict:
                lock_fd = self._acquire_publish_lock(target)
                if target.exists():
                    cur_sha = _sha256_bytes(target.read_bytes())
                    if cur_sha != expected_sha:
                        try:
                            tmp.unlink()
                        except OSError:
                            pass
                        return (
                            False,
                            "E_SAVE_CONFLICT",
                            f"Disk conflict on {target}: expected {expected_sha}, found {cur_sha}",
                        )
            for attempt in range(4):
                try:
                    os.replace(str(tmp), str(target))
                    return True, "", ""
                except PermissionError:
                    if attempt == 3:
                        raise
                    time.sleep(0.015)
        except PermissionError as exc:
            try:
                if tmp.exists():
                    tmp.unlink()
            except OSError:
                pass
            return False, "E_IO", f"Permission denied / file locked writing {target}: {exc}"
        except OSError as exc:
            try:
                if tmp.exists():
                    tmp.unlink()
            except OSError:
                pass
            return False, "E_IO", f"Failed writing {target}: {exc}"
        finally:
            if lock_fd is not None:
                self._release_publish_lock(lock_fd)

    def _validate_doc(
        self,
        doc: NativeDocument,
        max_errors: int = 50,
        validate_mode: str = "strict",
    ) -> dict[str, Any]:
        rep = doc.validate(capacity=max(1, int(max_errors)))
        all_errors: list[dict[str, Any]] = []
        introduced_errors: list[dict[str, Any]] = []
        preexisting_errors: list[dict[str, Any]] = []
        for iss in rep.issues:
            entry = {
                "category": "schema",
                "severity": "error",
                "code": iss["code"],
                "part_uri": "",
                "xpath": "",
                "message": f"Validation issue code={iss['code']} (introduced={iss['introduced']})",
                "error_code": f"V{iss['code']}",
            }
            all_errors.append(entry)
            if iss["introduced"]:
                introduced_errors.append(entry)
            else:
                preexisting_errors.append(entry)
        mode = validate_mode if validate_mode in ("strict", "new_only") else "strict"
        is_valid = (rep.introduced_issues == 0) if mode == "new_only" else rep.clean
        errors = introduced_errors if mode == "new_only" else all_errors
        return {
            "status": "ok",
            "ok": is_valid,
            "valid": is_valid,
            "validate_mode": mode,
            "error_count": len(errors),
            "new_error_count": rep.introduced_issues,
            "preexisting_error_count": rep.baseline_issues,
            "inherited_error_count": 0,
            "resolved_error_count": 0,
            "baseline_count": rep.baseline_issues,
            "introduced_count": rep.introduced_issues,
            "truncated": rep.truncated,
            "errors": errors,
            "preexisting_errors": preexisting_errors,
        }

    def package_save(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        with self._lock:
            st = self._get(str(req.get("session_id", "")))
            if st is None:
                return _err_envelope("E_SESSION_NOT_FOUND", "Unknown session")
            if st.read_only:
                return _err_envelope("E_CONFLICT", "Session is read-only")
            target_str = str(req.get("path", st.path)).strip()
            if not target_str:
                return _err_envelope("E_SCHEMA", "Save path is required")
            target = Path(target_str)
            force = bool(req.get("force", False))
            overwrite = bool(req.get("overwrite", True))
            # _document.py omits expected_sha256 when force=True and passes expected_sha256 otherwise.
            expected_sha = req.get("expected_sha256") or req.get("expected_disk_sha256")

            if target.exists():
                if not overwrite:
                    return _err_envelope("E_CONFLICT", f"Target already exists: {target}")
                if expected_sha and not force:
                    try:
                        cur_sha = _sha256_bytes(target.read_bytes())
                    except OSError as exc:
                        return _err_envelope("E_IO", f"Cannot read target {target}: {exc}")
                    if cur_sha != expected_sha:
                        return _err_envelope(
                            "E_SAVE_CONFLICT",
                            f"Disk conflict on {target}: expected {expected_sha}, found {cur_sha}",
                        )
            try:
                data = st.doc.save_zip()
            except OpenXmlError as exc:
                ag, msg = _map_abi_error(exc.code, exc.detail)
                return _err_envelope(ag, msg)
            ok, ecode, emsg = self._atomic_write(target, data, expected_sha=expected_sha, force=force)
            if not ok:
                return _err_envelope(ecode, emsg)
            digest = _sha256_bytes(data)
            if target_str == st.path or not st.path:
                st.path = target_str
                st.disk_sha256 = digest
            return {
                "status": "ok",
                "path": target_str,
                "sha256": digest,
                "byte_length": len(data),
                "document_version": st.version(),
            }

    def package_validate(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        with self._lock:
            st = self._get(str(req.get("session_id", "")))
            if st is None:
                return _err_envelope("E_SESSION_NOT_FOUND", "Unknown session")
            validate_mode = str(req.get("validate_mode", "strict"))
            try:
                return self._validate_doc(st.doc, int(req.get("max_errors", 50)), validate_mode=validate_mode)
            except OpenXmlError as exc:
                ag, msg = _map_abi_error(exc.code, exc.detail)
                return _err_envelope(ag, msg)

    def package_commit(self, payload: bytes | None, cb_ptr: Any = None, user_data: Any = None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        with self._lock:
            st = self._get(str(req.get("session_id", "")))
            if st is None:
                return _err_envelope("E_SESSION_NOT_FOUND", "Unknown session")
            if st.read_only:
                return _err_envelope("E_CONFLICT", "Session is read-only")
            target_str = str(req.get("path", st.path)).strip()
            if not target_str:
                return _err_envelope("E_SCHEMA", "Commit path is required")
            target = Path(target_str)
            raw_mode = req.get("validate", "strict")
            if raw_mode is False or str(raw_mode).lower() in ("none", "false"):
                mode = "none"
            elif raw_mode is True:
                mode = str(req.get("validate_mode", "strict"))
            else:
                mode = str(raw_mode)
            if mode not in ("none", "strict", "new_only"):
                mode = "strict"
            max_errors = int(req.get("max_errors", 50))
            force = bool(req.get("force", False))
            overwrite = bool(req.get("overwrite", True))
            expected_sha = req.get("expected_sha256") or req.get("expected_disk_sha256")

            if target.exists():
                if not overwrite:
                    return {
                        "status": "failed",
                        "committed": False,
                        "verified": False,
                        "conflict": True,
                        "stage": "preflight",
                        "path": target_str,
                        "errors": [{"code": "E_CONFLICT", "message": f"Target already exists: {target}"}],
                    }
                if expected_sha and not force:
                    try:
                        cur_sha = _sha256_bytes(target.read_bytes())
                    except OSError as exc:
                        return {
                            "status": "failed",
                            "committed": False,
                            "verified": False,
                            "retryable": True,
                            "stage": "preflight",
                            "path": target_str,
                            "errors": [{"code": "E_IO", "message": str(exc)}],
                        }
                    if cur_sha != expected_sha:
                        return {
                            "status": "failed",
                            "committed": False,
                            "verified": False,
                            "conflict": True,
                            "stage": "preflight",
                            "path": target_str,
                            "errors": [{"code": "E_SAVE_CONFLICT", "message": "Disk version changed"}],
                        }

            # Stage candidate bytes & validate before touching disk.
            try:
                cand_bytes = st.doc.save_zip()
            except OpenXmlError as exc:
                ag, msg = _map_abi_error(exc.code, exc.detail)
                return {
                    "status": "failed",
                    "committed": False,
                    "verified": False,
                    "stage": "stage",
                    "path": target_str,
                    "errors": [{"code": ag, "message": msg}],
                }

            try:
                val = self._validate_doc(st.doc, max_errors, validate_mode=mode)
            except OpenXmlError as exc:
                ag, msg = _map_abi_error(exc.code, exc.detail)
                return {
                    "status": "failed",
                    "committed": False,
                    "verified": False,
                    "stage": "validate",
                    "path": target_str,
                    "errors": [{"code": ag, "message": msg}],
                }
            if mode == "none":
                val_failed = False
            elif mode == "new_only":
                val_failed = val["introduced_count"] > 0
            else:
                val_failed = not val["ok"]
            if val_failed:
                return {
                    "status": "failed",
                    "committed": False,
                    "verified": False,
                    "retryable": True,
                    "stage": "validate",
                    "path": target_str,
                    "validation": val,
                    "errors": [{"code": "E_VALIDATION", "message": "Candidate validation failed"}],
                }

            # Run optional Python business validator against an isolated read-only candidate session.
            if cb_ptr:
                from ._cabi import CANDIDATE_VALIDATOR_CALLBACK

                cb = ctypes.cast(cb_ptr, CANDIDATE_VALIDATOR_CALLBACK)
                try:
                    cand_doc = self.env.open_zip(cand_bytes)
                    cand_doc.restrict_writes()
                except OpenXmlError as exc:
                    ag, msg = _map_abi_error(exc.code, exc.detail)
                    return {
                        "status": "failed",
                        "committed": False,
                        "verified": False,
                        "stage": "business_validate",
                        "path": target_str,
                        "validation": val,
                        "errors": [{"code": ag, "message": msg}],
                    }
                cand_sid = uuid.uuid4().hex
                self._sessions[cand_sid] = _SessionState(
                    session_id=cand_sid,
                    doc_type=st.doc_type,
                    doc=cand_doc,
                    read_only=True,
                )
                err_buf = ctypes.create_string_buffer(4096)
                try:
                    cb_rc = cb(
                        cand_sid.encode("utf-8"),
                        st.doc_type.encode("utf-8"),
                        user_data,
                        ctypes.addressof(err_buf),
                        len(err_buf),
                    )
                finally:
                    cand_st = self._sessions.pop(cand_sid, None)
                    if cand_st is not None:
                        cand_st.doc.close()
                if cb_rc != 0:
                    msg = err_buf.value.decode("utf-8", errors="replace") or "Business validation rejected candidate"
                    return {
                        "status": "failed",
                        "committed": False,
                        "verified": False,
                        "retryable": True,
                        "stage": "business_validate",
                        "path": target_str,
                        "validation": val,
                        "business_errors": [p.strip() for p in msg.split(";") if p.strip()],
                        "errors": [{"code": "E_CONFLICT", "message": msg}],
                    }

            ok, ecode, emsg = self._atomic_write(target, cand_bytes, expected_sha=expected_sha, force=force)
            if not ok:
                return {
                    "status": "failed",
                    "committed": False,
                    "verified": False,
                    "conflict": ecode in ("E_SAVE_CONFLICT", "E_CONFLICT"),
                    "retryable": True,
                    "stage": "write",
                    "path": target_str,
                    "validation": val,
                    "errors": [{"code": ecode, "message": emsg}],
                }
            digest = _sha256_bytes(cand_bytes)
            try:
                with self.env.open_zip(target.read_bytes()) as check_doc:
                    check_val = self._validate_doc(check_doc, max_errors, validate_mode=mode)
            except OpenXmlError as exc:
                ag, msg = _map_abi_error(exc.code, exc.detail)
                return {
                    "status": "failed",
                    "committed": True,
                    "verified": False,
                    "stage": "verify",
                    "path": target_str,
                    "sha256": digest,
                    "byte_length": len(cand_bytes),
                    "validation": val,
                    "errors": [{"code": ag, "message": msg}],
                }
            if mode == "none":
                verified = True
            elif mode == "new_only":
                verified = check_val["introduced_count"] == 0
            else:
                verified = check_val["ok"]
            if target_str == st.path:
                st.disk_sha256 = digest
            return {
                "status": "ok" if verified else "failed",
                "committed": True,
                "verified": verified,
                "stage": "verify",
                "path": target_str,
                "sha256": digest,
                "byte_length": len(cand_bytes),
                "document_version": st.version(),
                "validation": check_val,
                "errors": [] if verified else [{"code": "E_VALIDATION", "message": "Post-write verify failed"}],
            }
