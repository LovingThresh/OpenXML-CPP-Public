"""Stage real OOXML packages through the C ABI and inspect the durable result."""
from concurrent.futures import ThreadPoolExecutor
import ctypes as C
from hashlib import sha256
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from threading import Barrier
from xml.etree import ElementTree as ET

from flat_opc import H, P, U, read_zip
from leases import String

FIXTURES = Path(__file__).resolve().parents[1] / "fixtures/compatibility"
CONFLICT, READ_ONLY = 2005, 1007


class Borrow(C.Structure):
    _fields_ = [("root", U), ("revision", U)]


class Changes(C.Structure):
    _fields_ = [("root", U), ("base", U), ("revision", U), ("scope", C.c_uint32),
                ("count", C.c_uint32), ("reported", C.c_uint32), ("truncated", C.c_uint32)]


class PartChange(C.Structure):
    _fields_ = [("uri", H), ("length", C.c_uint32), ("padding", C.c_uint32),
                ("generation", U), ("kind", C.c_uint32), ("reserved", C.c_uint32)]


def text_fingerprints(xml):
    # Independently reproduce the legacy unit hash on plain paragraphs.
    result = []
    for paragraph in ET.fromstring(xml).iterfind(".//{*}p"):
        text = "".join(t.text or "" for t in paragraph.iterfind(".//{*}t"))
        value = 1469598103934665603
        for byte in text.encode():
            value = ((value ^ byte) * 1099511628211) & ((1 << 64) - 1)
        result.append(f"{value:016x}")
    return result


class Key(C.Structure):
    _fields_ = [("principal", String), ("epoch", U), ("client", String)]


class Receipt(C.Structure):
    _fields_ = [("revision", U), ("written", U), ("outcome", C.c_uint32), ("replayed", C.c_uint32)]


def string(data):
    return String(data, len(data), 0)


def run(library):
    lib = C.CDLL(str(library.resolve()))
    lib.openxml_doc_open_zip.argtypes = [H, H, U, H, P]
    lib.openxml_tx_stage.argtypes = [H, C.c_uint32, C.POINTER(Key), C.c_uint32, H, P]
    lib.openxml_blob_data.argtypes = [H, P, C.POINTER(U)]
    lib.openxml_stage_sha256.argtypes = [H, H, C.c_uint32]
    env = H()
    assert not lib.openxml_env_create(None, C.byref(env))
    assert not lib.openxml_env_record(env, 1)

    def open_doc(source):
        doc = H()
        assert not lib.openxml_doc_open_zip(env, source, len(source), None, C.byref(doc))
        return doc

    def take(lease):
        data, n = H(), U()
        assert not lib.openxml_blob_data(lease, C.byref(data), C.byref(n))
        value = C.string_at(data, n.value)
        lib.openxml_blob_release(lease)
        return value

    def saved(doc):
        lease = H()
        assert not lib.openxml_doc_save_zip(doc, C.byref(lease), None)
        return read_zip(take(lease))

    def stage(doc, name, xml, client=b"request", *, principal=b"alice", epoch=1, dry=False):
        key = Key(string(principal), epoch, string(client))
        tx, handle = H(), H()
        assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
        assert not lib.openxml_tx_write_xml(tx, C.byref(string(name.encode())), C.byref(string(xml)), None)
        assert not lib.openxml_tx_stage(tx, 0, C.byref(key), dry, None, C.byref(handle))
        assert lib.openxml_tx_rollback(tx) != 0
        lib.openxml_tx_release(tx)
        return handle

    def preview(handle):
        lease, digest = H(), C.create_string_buffer(65)
        assert not lib.openxml_stage_preview(handle, C.byref(lease))
        assert not lib.openxml_stage_sha256(handle, digest, len(digest))
        package = take(lease)
        assert digest.value == sha256(package).hexdigest().encode()
        return package

    def memory(handle, error=0):
        receipt, lease = Receipt(), H()
        assert lib.openxml_stage_finalize_memory(handle, C.byref(lease), C.byref(receipt)) == error
        lib.openxml_stage_release(handle)
        assert bool(lease) == (error == 0) and receipt.outcome == int(not error)
        data = take(lease) if lease else b""
        assert receipt.written == len(data)
        return receipt, data

    def file(handle, path, prior):
        digest = C.byref(string(sha256(prior).hexdigest().encode())) if prior is not None else None
        receipt = Receipt()
        code = lib.openxml_stage_finalize_file(handle, C.byref(string(str(path).encode())), digest, C.byref(receipt))
        lib.openxml_stage_release(handle)
        return code, receipt

    def published_projection(ext, name, old, new, scope, kind, same_text=True, expected_parts=None):
        source = (FIXTURES / ("baseline." + ext)).read_bytes()
        original = read_zip(source)
        before = original[name]
        changed = before.replace(old, new, 1)
        assert changed != before
        doc = open_doc(source)
        prior, current, base = H(), H(), Borrow()
        assert not lib.openxml_view_acquire(doc, C.byref(prior))
        assert not lib.openxml_view_borrow(prior, C.byref(base))
        handle = stage(doc, name, changed)
        assert saved(doc) == original
        result, output = memory(handle)
        assert not result.replayed and result.revision == 1
        replay, _ = memory(stage(doc, name, changed))
        assert replay.replayed and replay.revision == 1
        assert not lib.openxml_view_acquire(doc, C.byref(current))
        lib.openxml_doc_release(doc)

        def part(view, uri=name):
            lease = H()
            assert not lib.openxml_view_part(view, C.byref(string(uri.encode())), C.byref(lease), None)
            return take(lease)

        assert part(prior) == before and part(current) == changed
        text_part = {"docx": "word/document.xml", "pptx": "ppt/slides/slide1.xml"}.get(ext)
        if text_part:
            previous = text_fingerprints(part(prior, text_part))
            assert len(set(previous)) >= 2 and previous == text_fingerprints(part(prior, text_part))
            published = text_fingerprints(part(current, text_part))
            assert (previous == published) == same_text
        summary = Changes()
        if expected_parts is None:
            entry = PartChange()
            assert not lib.openxml_view_changes(current, C.byref(base), C.byref(summary), C.byref(entry), 1)
            assert (summary.root, summary.base, summary.revision) == (base.root, 0, 1)
            assert (summary.scope, summary.count, summary.reported, summary.truncated) == (scope, 1, 1, 0)
            assert (entry.kind, entry.generation, C.string_at(entry.uri, entry.length)) == (kind, 1, name.encode())
        else:
            entries = (PartChange * len(expected_parts))()
            assert not lib.openxml_view_changes(current, C.byref(base), C.byref(summary), entries, len(expected_parts))
            assert (summary.root, summary.base, summary.revision) == (base.root, 0, 1)
            assert (summary.scope, summary.count, summary.reported, summary.truncated) == (
                scope, len(expected_parts), len(expected_parts), 0)
            actual = {(C.string_at(e.uri, e.length).decode(), e.kind, e.generation) for e in entries}
            assert actual == set(expected_parts)
        lib.openxml_view_release(prior)
        lib.openxml_view_release(current)
        expected = {**original, name: changed}
        assert read_zip(output) == expected
        reopened = open_doc(output)
        persisted = saved(reopened)
        assert persisted == expected
        if text_part:
            assert text_fingerprints(persisted[text_part]) == published
        lib.openxml_doc_release(reopened)

    def replay_and_preview():
        source = (FIXTURES / "baseline.xlsx").read_bytes()
        base = read_zip(source)
        part = "xl/sharedStrings.xml"
        first = base[part].replace(b"Widgets", b"First")
        second = base[part].replace(b"Widgets", b"Second")
        assert first != second
        doc = open_doc(source)
        handle = stage(doc, part, second, dry=True)
        assert read_zip(preview(handle)) == {**base, part: second} and saved(doc) == base
        memory(handle, CONFLICT)
        handle = stage(doc, part, first)
        candidate = preview(handle)
        assert saved(doc) == base
        receipt, buf = memory(handle)
        assert buf == candidate and receipt.revision == 1 and not receipt.replayed
        assert read_zip(buf) == saved(doc) == {**base, part: first}
        receipt, _ = memory(stage(doc, part, second, b"intervening"))
        assert receipt.revision == 2
        replay, buf = memory(stage(doc, part, first))
        assert replay.replayed and replay.revision == 1 and buf == candidate
        memory(stage(doc, part, second), CONFLICT)
        assert saved(doc) == {**base, part: second}
        for version, identity in enumerate([dict(principal=b"bob"), dict(epoch=2)], 3):
            receipt, _ = memory(stage(doc, part, first, **identity))
            assert receipt.revision == version and not receipt.replayed
        replayed = H()
        assert not lib.openxml_doc_replay(doc, C.byref(replayed)) and saved(replayed) == saved(doc)
        lib.openxml_doc_release(replayed)
        pending = stage(doc, part, second, b"denied")
        assert not lib.openxml_doc_restrict_writes(doc)
        memory(pending, READ_ONLY)
        assert saved(doc) == {**base, part: first}
        lib.openxml_doc_release(doc)

    def deterministic_commits():
        source = (FIXTURES / "baseline.docx").read_bytes()
        part = "word/document.xml"
        original = read_zip(source)
        edited = original[part].replace(b"Widgets", b"Repeatable")
        assert edited != original[part]
        outputs = []
        for _ in range(2):
            doc = open_doc(source)
            pending = stage(doc, part, edited)
            lib.openxml_stage_release(pending)
            assert saved(doc) == original
            for i in range(2):
                receipt, buf = memory(stage(doc, part, edited, str(i).encode()))
                assert receipt.revision == i + 1 and not receipt.replayed
                assert read_zip(buf) == {**original, part: edited}
                outputs.append(buf)
            lib.openxml_doc_release(doc)
        assert len(set(outputs)) == 1

    def competing_files(directory, ext, part, marker):
        source = (FIXTURES / ("baseline." + ext)).read_bytes()
        base = read_zip(source)
        path = directory / ("正文." + ext)
        docs = [open_doc(source), open_doc(source)]
        variants = [base[part].replace(marker, label) for label in (b"First", b"Second")]
        assert variants[0] != variants[1]
        for prior in (source, None):
            # Missing target with an expected digest, then an existing target
            # in create-only mode. Neither failure may consume the key.
            if prior is None:
                path.write_bytes(source)
            status, receipt = file(stage(docs[0], part, variants[0]), path, prior)
            assert status == CONFLICT and not receipt.outcome and not receipt.written
            assert saved(docs[0]) == base and path.exists() == (prior is None)
        assert path.read_bytes() == source
        barrier = Barrier(2)

        def compete(i):
            handle = stage(docs[i], part, variants[i])
            barrier.wait(timeout=10)
            return file(handle, path, source)

        with ThreadPoolExecutor(2) as pool:
            results = list(pool.map(compete, (0, 1)))
        assert sorted(code for code, _ in results) == [0, CONFLICT]
        winner = next(i for i, (code, _) in enumerate(results) if not code)
        loser = 1 - winner
        output = path.read_bytes()
        receipt = results[winner][1]
        assert receipt.outcome == 1 and receipt.written == len(output) and receipt.revision == 1
        assert read_zip(output) == saved(docs[winner]) == {**base, part: variants[winner]}
        assert saved(docs[loser]) == base and not results[loser][1].outcome
        status, retried = file(stage(docs[loser], part, variants[loser]), path, output)
        assert not status and not retried.replayed and retried.revision == 1
        assert read_zip(path.read_bytes()) == {**base, part: variants[loser]}
        status, replay = file(stage(docs[winner], part, variants[winner]), path, source)
        assert not status and replay.replayed and replay.revision == 1
        assert read_zip(path.read_bytes())[part] == variants[loser]
        other = directory / ("out." + ext)
        status, created = file(stage(docs[winner], part, variants[winner], b"create"), other, None)
        assert not status and created.outcome == 1
        assert read_zip(other.read_bytes()) == {**base, part: variants[winner]}
        for doc in docs:
            lib.openxml_doc_release(doc)
        reopened = open_doc(path.read_bytes())
        assert saved(reopened) == {**base, part: variants[loser]}
        lib.openxml_doc_release(reopened)
        assert set(directory.iterdir()) == {path, other}

    # A literal local color or a tracked PresentationML master/layout/theme
    # dependency closure narrows the scope to affected parts. Untracked shared
    # dependencies, visibility changes, or unclassified replacements invalidate
    # all units.
    parts, document = 1, 2
    unknown, appearance, styles, theme, master, relations, content = 0, 1, 2, 3, 4, 6, 9
    published_projection("docx", "word/document.xml", b"17406D", b"12ABCD", parts, appearance)
    published_projection("docx", "word/document.xml", b"Widgets", b"Gadgets", document, content, False)
    published_projection("docx", "word/styles.xml", b'w:val="auto"', b'w:val="123456"', document, styles)
    published_projection("docx", "word/theme/theme1.xml", b"18A303", b"11BB22", document, theme)
    published_projection("docx", "docProps/core.xml", b"zh-CN", b"en-US", document, unknown)
    published_projection("pptx", "ppt/slides/slide1.xml", b"729FCF", b"FF11FF", parts, appearance)
    published_projection("pptx", "ppt/slides/slide1.xml", b"<p:sld ", b'<p:sld show="0" ', document, content)
    published_projection(
        "pptx",
        "ppt/slideMasters/slideMaster1.xml",
        b"000000",
        b"008800",
        parts,
        master,
        expected_parts={
            ("ppt/slideMasters/slideMaster1.xml", master, 1),
            ("ppt/slideLayouts/slideLayout1.xml", master, 0),
            ("ppt/slideLayouts/slideLayout2.xml", master, 0),
            ("ppt/slides/slide1.xml", master, 0),
            ("ppt/slides/slide2.xml", master, 0),
        },
    )
    published_projection("pptx", "ppt/slides/_rels/slide1.xml.rels",
                         b"slideLayout1.xml", b"slideLayout2.xml", document, relations)
    published_projection("xlsx", "xl/worksheets/sheet1.xml", b"<v>3.5</v>", b"<v>7.5</v>", document, content)
    replay_and_preview()
    deterministic_commits()
    for case in [("docx", "word/document.xml", b"Widgets"),
                 ("xlsx", "xl/sharedStrings.xml", b"Widgets"),
                 ("pptx", "ppt/slides/slide1.xml", b"Overview")]:
        with TemporaryDirectory() as directory:
            competing_files(Path(directory), *case)
    assert not lib.openxml_env_destroy(env)
    print("Preview, replay, digest fences, conflicting writers and durable retries OK")


if __name__ == "__main__":
    run(Path(sys.argv[1]))
