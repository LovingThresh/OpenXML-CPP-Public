"""Conformance tests for O(1) streaming WordStoryReader and word.stories.read_story."""
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
import ctypes as C
import hashlib
from pathlib import Path
import sys
import tempfile

from leases import String
from sheet_matrix import Book, pinned, string
from word_math import ResultView, decode_value_tree
from word_structure import CONFIG, HEADER_FOOTER, NOTE, Header, Note, Section, para
from word_text import B, HEADER, I, execute, source, tree

OP_READ_STORY = 0x01090001
OP_ADD_PARAGRAPH = 0x01020001
SCOPE_BODY = 0
SCOPE_HEADER = 1
SCOPE_FOOTER = 2
SCOPE_FOOTNOTE = 3
SCOPE_ENDNOTE = 4
SCOPE_COMMENT = 5
STEP_PARAGRAPH = 0
STEP_EOF = 1
STEP_WINDOW_END = 2


class StoryReaderOptions(C.Structure):
    _fields_ = HEADER + [
        ("part_uri", String),
        ("max_zip_bytes", C.c_uint64),
        ("max_relationship_bytes", C.c_uint64),
        ("max_part_bytes", C.c_uint64),
        ("max_paragraph_group_bytes", C.c_uint64),
        ("offset", C.c_uint64),
        ("limit", I),
        ("part_index", I),
        ("scope", I),
        ("reserved_tail", I),
    ]


class StoryParagraph(C.Structure):
    _fields_ = HEADER + [
        ("part_uri", String),
        ("paragraph_id", String),
        ("record_id", String),
        ("text", String),
        ("ordinal", C.c_uint64),
        ("table_depth", I),
        ("textbox_depth", I),
        ("scope", I),
        ("reserved_tail", I),
    ]


class StoryReaderStats(C.Structure):
    _fields_ = HEADER + [
        ("paragraphs_read", C.c_uint64),
        ("paragraphs_scanned", C.c_uint64),
        ("zip_bytes", C.c_uint64),
        ("declared_bytes", C.c_uint64),
        ("inflated_bytes", C.c_uint64),
        ("peak_parser_bytes", C.c_uint64),
        ("part_uri", String),
        ("scope", I),
        ("reserved_tail", I),
    ]


class CmdReadStory(C.Structure):
    _fields_ = HEADER + [
        ("story", String),
        ("part_uri", String),
        ("offset", C.c_uint64),
        ("limit", I),
        ("reserved", I),
    ]


class CmdAddParagraph(C.Structure):
    _fields_ = HEADER + [
        ("anchor", String),
        ("position", String),
        ("text", String),
        ("runs", C.c_void_p),
        ("style", String),
        ("paragraph_format", C.c_void_p),
        ("author", String),
        ("track_revisions", B),
        ("_reserved_tail", B * 7),
    ]


def bind_story_api(lib):
    ptr = C.c_void_p
    lib.openxml_word_story_reader_open.argtypes = [ptr, C.POINTER(String), C.POINTER(StoryReaderOptions), ptr, C.POINTER(ptr)]
    lib.openxml_word_story_reader_open.restype = C.c_int32
    lib.openxml_word_story_reader_next.argtypes = [ptr, C.POINTER(I), C.POINTER(StoryParagraph), ptr]
    lib.openxml_word_story_reader_next.restype = C.c_int32
    lib.openxml_word_story_reader_skip.argtypes = [ptr, C.c_uint64, C.POINTER(C.c_uint64), ptr]
    lib.openxml_word_story_reader_skip.restype = C.c_int32
    lib.openxml_word_story_reader_stats.argtypes = [ptr, C.POINTER(StoryReaderStats)]
    lib.openxml_word_story_reader_stats.restype = C.c_int32
    lib.openxml_word_story_reader_release.argtypes = [ptr]
    lib.openxml_word_story_reader_release.restype = None


def s_text(s: String) -> str:
    if not s.ptr or not s.length:
        return ""
    return C.string_at(s.ptr, s.length).decode("utf-8")


def read_story_view(lib, view, story: str, part_uri: str | None = None, offset: int = 0, limit: int = 0):
    bits = 0
    req = CmdReadStory(size=C.sizeof(CmdReadStory), story=string(story))
    if part_uri is not None:
        req.part_uri = string(part_uri)
        bits |= 1 << 0
    if offset:
        req.offset = offset
        bits |= 1 << 1
    if limit:
        req.limit = limit
        bits |= 1 << 2
    req.bits = bits
    res = C.c_void_p()
    assert lib.openxml_view_exec(view, OP_READ_STORY, C.byref(req), C.byref(res), None) == 0
    try:
        ptr = lib.openxml_result_as_value(res)
        return decode_value_tree(ResultView.from_address(ptr))
    finally:
        lib.openxml_result_release(res)


def read_all_story(lib, env, path: str, scope: int, part_index: int = 0, part_uri: str | None = None):
    opts = StoryReaderOptions(size=C.sizeof(StoryReaderOptions), scope=scope, part_index=part_index)
    opts.bits = (1 << 7) | (1 << 8)
    if part_uri is not None:
        opts.part_uri = string(part_uri)
        opts.bits |= 1 << 0
    path_s = string(path)
    reader = C.c_void_p()
    rc = lib.openxml_word_story_reader_open(env, C.byref(path_s), C.byref(opts), None, C.byref(reader))
    assert rc == 0, f"open failed: {rc}"
    out = []
    try:
        while True:
            step = I(99)
            p = StoryParagraph(size=C.sizeof(StoryParagraph))
            rc = lib.openxml_word_story_reader_next(reader, C.byref(step), C.byref(p), None)
            assert rc == 0, f"next failed: {rc}"
            if step.value in (STEP_EOF, STEP_WINDOW_END):
                break
            assert step.value == STEP_PARAGRAPH
            out.append({
                "ordinal": p.ordinal,
                "table_depth": p.table_depth,
                "textbox_depth": p.textbox_depth,
                "part_uri": s_text(p.part_uri),
                "paragraph_id": s_text(p.paragraph_id),
                "record_id": s_text(p.record_id),
                "text": s_text(p.text),
            })
        stats = StoryReaderStats(size=C.sizeof(StoryReaderStats))
        assert lib.openxml_word_story_reader_stats(reader, C.byref(stats)) == 0
        return out, stats, s_text(stats.part_uri)
    finally:
        lib.openxml_word_story_reader_release(reader)


def check_continuation(lib, env):
    # Separate views can have active continuations at the same time. A page
    # can end inside a paragraph group, or immediately before an empty p.
    nested = ('<x:p q:paraId="12345678"><x:r><x:t>first</x:t><x:txbxContent>'
              + para("23456789", "nested") + '<x:p/></x:txbxContent>'
              '<x:t>last</x:t></x:r></x:p><x:p/>')
    body = nested + "".join(para(f"{i:08X}", f"row-{i}") for i in range(1, 1021))
    with Book(lib, env, source(body, header=True)) as doc:
        with pinned(doc) as old:
            initial = read_story_view(lib, old, "body", limit=1)
            assert initial["text"] == "firstlast" and initial["has_more"]
            execute(doc, OP_ADD_PARAGRAPH, CmdAddParagraph(bits=1 << 2, text=string("unsaved")))
            with pinned(doc) as new:
                expected = read_story_view(lib, new, "body")["paragraphs"]
                assert len(expected) == 1025 and expected[-1]["text"] == "unsaved"
                collected = []
                for limit in (1, 1, 1, 1, 125, 512, 384):
                    page = read_story_view(lib, new, "body", offset=len(collected), limit=limit)
                    collected.extend(page["paragraphs"])
                    assert page["count"] == limit and page["status"] == "window_end"
                    assert page["has_more"] == (len(collected) < len(expected))
                assert collected == expected
                assert collected[1]["textbox_depth"] == 1 and collected[1]["text"] == "nested"
                assert read_story_view(lib, new, "body", offset=1025, limit=1)["count"] == 0
                assert read_story_view(lib, new, "body", offset=990, limit=80)["paragraphs"] == expected[990:]
                assert read_story_view(lib, new, "body", offset=0, limit=1)["has_more"]
                assert read_story_view(lib, new, "header", offset=1, limit=1)["count"] == 0
                assert read_story_view(lib, new, "body", "/word/document.xml", 1, 2)["paragraphs"] == expected[1:3]

                def read_at(i):
                    return read_story_view(lib, new, "body", offset=i, limit=17)["paragraphs"]

                offsets = (17, 0, 34, 1, 1024, 4, 1008, 1008)
                with ThreadPoolExecutor(max_workers=4) as pool:
                    assert list(pool.map(read_at, offsets)) == [expected[i:i + 17] for i in offsets]
            old_tail = read_story_view(lib, old, "body", offset=1, limit=1024)
            assert old_tail["count"] == 1023 and not old_tail["has_more"]
            assert old_tail["paragraphs"][0]["text"] == "nested" and "unsaved" not in old_tail["text"]


def main() -> None:
    lib = C.CDLL(sys.argv[1])
    lib.openxml_env_create.argtypes = [C.c_void_p, C.POINTER(C.c_void_p)]
    lib.openxml_env_destroy.argtypes = [C.c_void_p]
    lib.openxml_env_budget.argtypes = [C.c_void_p, C.c_uint32, C.POINTER(C.c_uint64), C.POINTER(C.c_uint64)]
    lib.openxml_view_acquire.argtypes = [C.c_void_p, C.POINTER(C.c_void_p)]
    lib.openxml_view_release.argtypes = [C.c_void_p]
    lib.openxml_view_exec.argtypes = [C.c_void_p, C.c_uint32, C.c_void_p, C.POINTER(C.c_void_p), C.c_void_p]
    lib.openxml_result_as_value.argtypes = [C.c_void_p]
    lib.openxml_result_as_value.restype = C.c_void_p
    lib.openxml_result_release.argtypes = [C.c_void_p]
    bind_story_api(lib)
    env = C.c_void_p()
    assert lib.openxml_env_create(None, C.byref(env)) == 0
    try:
        check_continuation(lib, env)
        original = source(para("11111111", "正文第一段") + para("22222222", "正文第二段"))
        head = tree(text="机密合同页眉")
        foot = tree(text="保密页脚")
        with Book(lib, env, original) as doc:
            execute(doc, HEADER_FOOTER, Header(bits=7, kind=string("default"), header=C.addressof(head),
                                               footer=C.addressof(foot)))
            execute(doc, NOTE, Note(body=string("正文第一段"), text=string("脚注内容")))

            with pinned(doc) as v1:
                add = CmdAddParagraph(size=C.sizeof(CmdAddParagraph), bits=1 << 2, text=string("新增第二版段落"))
                execute(doc, OP_ADD_PARAGRAPH, add)

                # Pinned v1 must stay isolated from the newly added paragraph.
                j1 = read_story_view(lib, v1, "body")
                assert "正文第一段" in j1["text"] and "新增第二版段落" not in j1["text"], j1

                with pinned(doc) as v2:
                    j2 = read_story_view(lib, v2, "body")
                    assert "新增第二版段落" in j2["text"] and j2["status"] == "complete", j2
                    j_hdr = read_story_view(lib, v2, "header")
                    assert j_hdr["text"] == "机密合同页眉" and j_hdr["count"] == 1, j_hdr
                    j_ftr = read_story_view(lib, v2, "footer")
                    assert j_ftr["text"] == "保密页脚" and j_ftr["count"] == 1, j_ftr
                    j_fn = read_story_view(lib, v2, "footnote")
                    assert "脚注内容" in j_fn["text"], j_fn

                    # Window stop check
                    jw = read_story_view(lib, v2, "body", offset=1, limit=1)
                    assert jw["status"] == "window_end" and jw["count"] == 1 and jw["paragraphs"][0]["text"] == "正文第二段", jw

            saved = doc.save()

        with tempfile.TemporaryDirectory() as td:
            out_path = str(Path(td) / "story_check.docx")
            Path(out_path).write_bytes(saved)

            body_paras, bst, _ = read_all_story(lib, env, out_path, SCOPE_BODY)
            assert [p["text"] for p in body_paras] == ["正文第一段", "正文第二段", "新增第二版段落"], body_paras
            assert bst.paragraphs_read == 3
            assert bst.declared_bytes > 0 and bst.inflated_bytes == bst.declared_bytes

            hdr_paras, _, huri = read_all_story(lib, env, out_path, SCOPE_HEADER, 0)
            assert [p["text"] for p in hdr_paras] == ["机密合同页眉"], hdr_paras

            # Explicit part_uri with leading '/' matches cleanly.
            hdr2, _, _ = read_all_story(lib, env, out_path, SCOPE_HEADER, 0, "/" + huri)
            assert [p["text"] for p in hdr2] == ["机密合同页眉"]

            ftr_paras, _, _ = read_all_story(lib, env, out_path, SCOPE_FOOTER, 0)
            assert [p["text"] for p in ftr_paras] == ["保密页脚"], ftr_paras

            fn_paras, _, _ = read_all_story(lib, env, out_path, SCOPE_FOOTNOTE, 0)
            assert any("脚注内容" in p["text"] for p in fn_paras), fn_paras

        # 2. Multi-section shared header reuse (explicit shared rId) and engine section-level split.
        rel_ns = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
        multi_shared_src = source(
            para("33333331", "第一节正文")
            + f'<x:p q:paraId="33333332"><x:pPr><x:sectPr><x:headerReference xmlns:r="{rel_ns}" x:type="default" r:id="rh"/></x:sectPr></x:pPr></x:p>'
            + para("33333333", "第二节正文"),
            header=True,
        )
        shared_hdr = tree(text="共享节页眉")
        sec2_hdr = tree(text="第二节独立页眉")
        # 2a. Explicit shared header1.xml referenced by both sections -> only 1 distinct header part.
        with tempfile.TemporaryDirectory() as td:
            shared_path = str(Path(td) / "explicit_shared_hdr.docx")
            Path(shared_path).write_bytes(multi_shared_src)
            hp0, _, _ = read_all_story(lib, env, shared_path, SCOPE_HEADER, 0)
            assert [p["text"] for p in hp0] == ["DRAFT"], hp0
            opts = StoryReaderOptions(size=C.sizeof(StoryReaderOptions), bits=(1 << 7) | (1 << 8),
                                      scope=SCOPE_HEADER, part_index=1)
            ps = string(shared_path)
            bad_reader = C.c_void_p()
            rc = lib.openxml_word_story_reader_open(env, C.byref(ps), C.byref(opts), None, C.byref(bad_reader))
            if bad_reader.value:
                lib.openxml_word_story_reader_release(bad_reader)
            assert rc == 2001 and not bad_reader.value, (rc, bad_reader.value)

        # 2b. Editing section 0 splits section 1 to preserve its prior header; editing section 1 updates header:1.
        multi_src = source(
            para("33333331", "第一节正文")
            + '<x:p q:paraId="33333332"><x:pPr><x:sectPr><x:type x:val="nextPage"/></x:sectPr></x:pPr></x:p>'
            + para("33333333", "第二节正文")
        )
        with Book(lib, env, multi_src) as doc:
            execute(doc, HEADER_FOOTER, Header(bits=11, kind=string("default"), header=C.addressof(shared_hdr), section=0))
            with pinned(doc) as v_pre:
                assert read_story_view(lib, v_pre, "header:0")["text"] == "共享节页眉"
                assert read_story_view(lib, v_pre, "header:1")["text"] == ""
            execute(doc, HEADER_FOOTER, Header(bits=11, kind=string("default"), header=C.addressof(sec2_hdr), section=1))
            with pinned(doc) as v_split:
                jh0 = read_story_view(lib, v_split, "header:0")
                jh1 = read_story_view(lib, v_split, "header:1")
                assert jh0["text"] == "共享节页眉", jh0
                assert jh1["text"] == "第二节独立页眉", jh1
            split_bytes = doc.save()
            with tempfile.TemporaryDirectory() as td:
                split_path = str(Path(td) / "split_hdr.docx")
                Path(split_path).write_bytes(split_bytes)
                hp0, _, _ = read_all_story(lib, env, split_path, SCOPE_HEADER, 0)
                hp1, _, _ = read_all_story(lib, env, split_path, SCOPE_HEADER, 1)
                assert [p["text"] for p in hp0] == ["共享节页眉"], hp0
                assert [p["text"] for p in hp1] == ["第二节独立页眉"], hp1
                opts = StoryReaderOptions(size=C.sizeof(StoryReaderOptions), bits=(1 << 7) | (1 << 8),
                                          scope=SCOPE_HEADER, part_index=2)
                ps = string(split_path)
                bad_reader = C.c_void_p()
                rc = lib.openxml_word_story_reader_open(env, C.byref(ps), C.byref(opts), None, C.byref(bad_reader))
                if bad_reader.value:
                    lib.openxml_word_story_reader_release(bad_reader)
                assert rc == 2001 and not bad_reader.value, (rc, bad_reader.value)

        # 3. >120 KiB single paragraph via word.stories.read_story (in-memory multi-chunk,
        # varied segments keep deflate ratio realistic below the ZIP-bomb guard).
        big_text = "".join(
            f"第{i:04d}段_长段落跨块中文校验_{hashlib.sha256(str(i).encode()).hexdigest()}_"
            for i in range(1300)
        )
        assert len(big_text.encode("utf-8")) > 120 * 1024
        long_src = source(para("44444441", big_text) + para("44444442", "尾段"))
        with Book(lib, env, long_src) as doc, pinned(doc) as v_long:
            jl = read_story_view(lib, v_long, "body")
            assert jl["count"] == 2 and jl["status"] == "complete", jl["count"]
            assert jl["paragraphs"][0]["text"] == big_text
            assert jl["paragraphs"][1]["text"] == "尾段"

        # 4. Verify configure_section continuous break creates second section cleanly with inherited header.
        sec_src = source(para("55555551", "首段"))
        with Book(lib, env, sec_src) as doc:
            execute(doc, HEADER_FOOTER, Header(bits=3, kind=string("default"), header=C.addressof(shared_hdr)))
            execute(doc, CONFIG, Section(bits=513, kind=string("continuous"), action=2))
            with pinned(doc) as v_sec:
                assert read_story_view(lib, v_sec, "header:0")["text"] == "共享节页眉"

        for acct in range(7):
            used, limit = C.c_uint64(), C.c_uint64()
            assert lib.openxml_env_budget(env, acct, C.byref(used), C.byref(limit)) == 0
            assert used.value == 0, (acct, used.value)
        print("conformance_word_stories PASSED")
    finally:
        assert lib.openxml_env_destroy(env) == 0


if __name__ == "__main__":
    main()
