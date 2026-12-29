"""End-to-end conformance test for fixed-revision MVCC WordprocessingML render view projections."""
from __future__ import annotations

import ctypes as C
from pathlib import Path
import sys

from leases import String
from sheet_matrix import Book, pinned, string
from word_structure import HEADER_FOOTER, Header, para
from word_text import B, HEADER, I, execute, source, tree

H = C.c_void_p
U = C.c_uint64


class Slice(C.Structure):
    _fields_ = [("ptr", H), ("len", C.c_uint64), ("elem_stride", C.c_uint32), ("reserved", C.c_uint32)]


class ChangeSet(C.Structure):
    _fields_ = [("root", U), ("base", U), ("revision", U),
                ("scope", I), ("count", I), ("reported", I), ("truncated", I)]


class PartChange(C.Structure):
    _fields_ = [("uri", String), ("generation", U), ("kind", I), ("reserved", I)]


def bind(lib):
    lib.openxml_env_create.argtypes = [H, C.POINTER(H)]
    lib.openxml_env_destroy.argtypes = [H]
    lib.openxml_env_budget.argtypes = [H, I, C.POINTER(U), C.POINTER(U)]
    lib.openxml_view_acquire.argtypes = [H, C.POINTER(H)]
    lib.openxml_view_release.argtypes = [H]
    lib.openxml_view_borrow.argtypes = [H, H]
    lib.openxml_view_changes.argtypes = [H, H, C.POINTER(ChangeSet), C.POINTER(PartChange), I]
    lib.openxml_result_release.argtypes = [H]
    lib.openxml_tx_begin.argtypes = [H, H, C.POINTER(H)]
    lib.openxml_tx_write_xml.argtypes = [H, C.POINTER(String), C.POINTER(String), H]
    lib.openxml_tx_prepare.argtypes = [H, C.POINTER(U), H]
    lib.openxml_tx_publish.argtypes = [H, U]
    lib.openxml_tx_release.argtypes = [H]
    for fn in (
        "openxml_view_project_word_styles",
        "openxml_view_project_word_numbering",
        "openxml_view_project_word_layout",
        "openxml_view_project_word_tables",
        "openxml_view_project_word_text",
        "openxml_view_project_word_fields",
        "openxml_view_project_word_bookmarks",
        "openxml_view_project_word_media",
    ):
        getattr(lib, fn).argtypes = [H, H, C.POINTER(H), H]
        getattr(lib, fn).restype = C.c_int32
    for fn in (
        "openxml_result_as_word_styles",
        "openxml_result_as_word_numbering",
        "openxml_result_as_word_layout",
        "openxml_result_as_word_tables",
        "openxml_result_as_word_text",
        "openxml_result_as_word_fields",
        "openxml_result_as_word_bookmarks",
        "openxml_result_as_word_media",
    ):
        getattr(lib, fn).argtypes = [H]
        getattr(lib, fn).restype = H


def write_xml(lib, doc, uri: str, xml: str):
    tx = H()
    assert lib.openxml_tx_begin(doc.doc, None, C.byref(tx)) == 0
    try:
        u = string(uri)
        b = string(xml)
        assert lib.openxml_tx_write_xml(tx, C.byref(u), C.byref(b), None) == 0
        cand = U()
        assert lib.openxml_tx_prepare(tx, C.byref(cand), None) == 0
        assert lib.openxml_tx_publish(tx, cand) == 0
    finally:
        lib.openxml_tx_release(tx)


def main() -> None:
    lib = C.CDLL(sys.argv[1])
    bind(lib)
    env = H()
    assert lib.openxml_env_create(None, C.byref(env)) == 0
    try:
        body = (
            para("11111111", "Title")
            + '<x:p q:paraId="22222222"><x:r><x:rPr><x:color x:val="112233"/></x:rPr><x:t>Colored</x:t></x:r></w:p>'.replace("</w:p>", "</x:p>")
            + '<x:tbl><x:tblGrid><x:gridCol x:w="2000"/><x:gridCol x:w="2000"/></x:tblGrid>'
            + '<x:tr><x:tc><x:p><x:r><x:t>C0</x:t></x:r></x:p></x:tc><x:tc><x:p><x:r><x:t>C1</x:t></x:r></x:p></x:tc></x:tr></x:tbl>'
        )
        src = source(body)
        hdr = tree(text="Running Header")
        with Book(lib, env, src) as doc:
            execute(doc, HEADER_FOOTER, Header(bits=3, kind=string("default"), header=C.addressof(hdr)))
            with pinned(doc) as v1:
                class Borrow(C.Structure):
                    _fields_ = [("root", U), ("revision", U)]
                b1 = Borrow()
                assert lib.openxml_view_borrow(v1, C.byref(b1)) == 0

                # Project all 8 views on v1 and verify non-null typed handles.
                for proj, as_fn in (
                    ("openxml_view_project_word_styles", "openxml_result_as_word_styles"),
                    ("openxml_view_project_word_numbering", "openxml_result_as_word_numbering"),
                    ("openxml_view_project_word_layout", "openxml_result_as_word_layout"),
                    ("openxml_view_project_word_tables", "openxml_result_as_word_tables"),
                    ("openxml_view_project_word_text", "openxml_result_as_word_text"),
                    ("openxml_view_project_word_fields", "openxml_result_as_word_fields"),
                    ("openxml_view_project_word_bookmarks", "openxml_result_as_word_bookmarks"),
                    ("openxml_view_project_word_media", "openxml_result_as_word_media"),
                ):
                    res = H()
                    assert getattr(lib, proj)(v1, None, C.byref(res), None) == 0, proj
                    assert getattr(lib, as_fn)(res), as_fn
                    lib.openxml_result_release(res)

                # Color-only change preserving exact plain-text fingerprint -> PARTS + APPEARANCE.
                from flat_opc import read_zip
                parts = read_zip(doc.save())
                doc_xml = parts["word/document.xml"].decode("utf-8")
                assert "112233" in doc_xml
                write_xml(lib, doc, "word/document.xml", doc_xml.replace("112233", "AA5500", 1))
                with pinned(doc) as v2:
                    cs = ChangeSet()
                    pc = (PartChange * 4)()
                    assert lib.openxml_view_changes(v2, C.byref(b1), C.byref(cs), pc, 4) == 0
                    assert cs.scope == 1 and cs.reported == 1 and pc[0].kind == 1, (cs.scope, cs.reported, pc[0].kind)

        for acct in range(7):
            used, limit = U(), U()
            assert lib.openxml_env_budget(env, acct, C.byref(used), C.byref(limit)) == 0
            assert used.value == 0, (acct, used.value)
        print("conformance_word_render_view PASSED")
    finally:
        assert lib.openxml_env_destroy(env) == 0


if __name__ == "__main__":
    main()
