"""Exercise Word comments, threaded replies, revisions, protection and Office 2021 document tasks."""
import ctypes as C
from pathlib import Path
import re
import sys
from xml.etree import ElementTree as ET

from flat_opc import H, U, read_zip
from leases import String
from sheet_matrix import Book, Slice, pinned, string
from transactions import WORD, Report
from vectors import make
from word_text import HEADER, B, I, MAIN, PID, SPACE, W, W14, Edit, Replace, execute, source, text

ADD_COMMENT = 0x01060001
MANAGE_COMMENTS = 0x01060002
SET_TRACK = 0x01060003
MANAGE_REVISIONS = 0x01060004
PROTECT_DOC = 0x01060005
ADD_TASK = 0x01060006
UPDATE_TASK = 0x01060007
REPLACE = 0x01020004

CM_LIST, CM_REPLY, CM_SET_DONE, CM_RESOLVE, CM_EDIT, CM_DELETE = range(6)
REV_LIST, REV_ACCEPT_ALL, REV_REJECT_ALL, REV_ACCEPT_ONE, REV_REJECT_ONE, REV_ACCEPT_SEL, REV_REJECT_SEL = range(7)
TRI_UNSET, TRI_NO, TRI_YES = 0, 1, 2

W15 = "http://schemas.microsoft.com/office/word/2012/wordml"
W16CID = "http://schemas.microsoft.com/office/word/2016/wordml/cid"
W16CEX = "http://schemas.microsoft.com/office/word/2018/wordml/cex"
DT = "http://schemas.microsoft.com/office/tasks/2019/documenttasks"
STRICT_W = "http://purl.oclc.org/ooxml/wordprocessingml/main"
STRICT_REL = "http://purl.oclc.org/ooxml/officeDocument/relationships"
STRICT_PKGREL = "http://schemas.openxmlformats.org/package/2006/relationships"

GUID_RE = re.compile(r"^\{[0-9A-F]{8}-[0-9A-F]{4}-[0-9A-F]{4}-[0-9A-F]{4}-[0-9A-F]{12}\}$")


class AddComment(C.Structure):
    _fields_ = HEADER + [
        ("block_id", String),
        ("quote", String),
        ("expected_hash", String),
        ("text", String),
        ("author", String),
        ("initials", String),
        ("timestamp_utc", String),
        ("start_offset", I),
        ("end_offset", I),
        ("allow_overlap", B),
        ("_tail", B * 7),
    ]


class ManageComments(C.Structure):
    _fields_ = HEADER + [
        ("comment_id", String),
        ("text", String),
        ("author", String),
        ("initials", String),
        ("timestamp_utc", String),
        ("action", B),
        ("done", B),
        ("_tail", B * 6),
    ]


class SetTrackRevisions(C.Structure):
    _fields_ = HEADER + [("enabled", B), ("_tail", B * 7)]


class ManageRevisions(C.Structure):
    _fields_ = HEADER + [
        ("revision_id", String),
        ("revision_ids", Slice),
        ("action", B),
        ("_tail", B * 7),
    ]


class ProtectDoc(C.Structure):
    _fields_ = HEADER + [
        ("kind", String),
        ("enforce", B),
        ("allow_formatting", B),
        ("_tail", B * 6),
    ]


class AddTask(C.Structure):
    _fields_ = HEADER + [("comment_id", String), ("assignee", String), ("due_utc", String)]


class UpdateTask(C.Structure):
    _fields_ = HEADER + [("task_id", String), ("assignee", String), ("done", B), ("_tail", B * 7)]


def clean_source(body, settings=None, extra_parts=None, extra_rels=None, extra_types=None):
    data = source(body)
    parts = read_zip(data)
    # Replace fontTable to keep baseline zero-issue validation (fixture has pre-existing charSet warnings).
    parts["word/fontTable.xml"] = f'<w:fonts xmlns:w="{WORD}"><w:font w:name="Arial"/></w:fonts>'.encode()
    if settings is not None:
        parts["word/settings.xml"] = settings.encode()
        if "settings.xml" not in parts.get("word/_rels/document.xml.rels", b"").decode("utf8", "ignore"):
            rel_path = "word/_rels/document.xml.rels"
            rel_xml = parts[rel_path].decode()
            parts[rel_path] = rel_xml.replace(
                "</Relationships>",
                '<Relationship Id="rSet" '
                'Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings" '
                'Target="settings.xml"/></Relationships>',
            ).encode()
        ct_xml = parts["[Content_Types].xml"].decode()
        if "/word/settings.xml" not in ct_xml:
            parts["[Content_Types].xml"] = ct_xml.replace(
                "</Types>",
                '<Override PartName="/word/settings.xml" '
                'ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"/></Types>',
            ).encode()
    if extra_parts:
        for k, v in extra_parts.items():
            parts[k] = v if isinstance(v, bytes) else v.encode()
    if extra_rels:
        rel_path = "word/_rels/document.xml.rels"
        parts[rel_path] = parts[rel_path].decode().replace("</Relationships>", extra_rels + "</Relationships>").encode()
    if extra_types:
        parts["[Content_Types].xml"] = parts["[Content_Types].xml"].decode().replace(
            "</Types>", extra_types + "</Types>"
        ).encode()
    return make(parts.items())


def assert_valid_zero(lib, doc):
    report = Report()
    assert not lib.openxml_doc_validate(doc.doc, None, C.byref(report), None, 0, None)
    assert (report.historical, report.current, report.introduced) == (0, 0, 0), (
        report.historical, report.current, report.introduced
    )


def str_slice(values):
    arr = (String * len(values))(*[string(v) for v in values])
    return arr, Slice(C.cast(arr, H), len(values), C.sizeof(String))


def execute_list(doc, op, req, changed):
    req.size = C.sizeof(req)
    before = doc.revision()
    receipt = Edit()
    code = doc.lib.openxml_cmd_exec(doc.doc, None, op, C.byref(req), C.byref(receipt), None)
    assert code == 0, (hex(op), code)
    assert doc.revision() == before
    assert (receipt.changed, receipt.revision) == (changed, before)


def two_author_revisions_and_markers(lib, env):
    body = (
        '<x:p q:paraId="10000001">'
        '<x:bookmarkStart x:id="5" x:name="ClauseA"/>'
        '<x:r><x:t xml:space="preserve">Start </x:t></x:r>'
        '<x:ins x:id="1" x:author="Alice"><x:r><x:t>alice_add</x:t></x:r></x:ins>'
        '<x:del x:id="2" x:author="Bob"><x:r><x:delText xml:space="preserve"> bob_del</x:delText></x:r></x:del>'
        '<x:ins x:id="3" x:author="Alice"><x:r><x:t xml:space="preserve"> drop_me</x:t></x:r></x:ins>'
        '<x:del x:id="4" x:author="Bob"><x:r><x:delText xml:space="preserve"> gone</x:delText></x:r></x:del>'
        '<x:bookmarkEnd x:id="5"/>'
        '</x:p>'
    )
    original = clean_source(body)
    with Book(lib, env, original) as doc:
        assert_valid_zero(lib, doc)
        execute_list(doc, MANAGE_REVISIONS, ManageRevisions(bits=4, action=REV_LIST), changed=4)
        # Accept Alice's insertion (1) and reject Bob's deletion (2) -> both kept as normal <w:t>
        execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=5, action=REV_ACCEPT_ONE, revision_id=string("1")))
        execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=5, action=REV_REJECT_ONE, revision_id=string("2")))
        execute_list(doc, MANAGE_REVISIONS, ManageRevisions(bits=4, action=REV_LIST), changed=2)
        # Reject Alice's insertion (3) and accept Bob's deletion (4) -> both removed
        ids3_buf, ids3_sl = str_slice(["3"])
        execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=6, action=REV_REJECT_SEL, revision_ids=ids3_sl), expected=0, changed=1)
        ids4_buf, ids4_sl = str_slice(["4"])
        execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=6, action=REV_ACCEPT_SEL, revision_ids=ids4_sl), expected=0, changed=1)
        assert_valid_zero(lib, doc)
        saved = doc.save()
    with Book(lib, env, saved) as reopened:
        assert read_zip(reopened.save()) == read_zip(saved)
        execute_list(reopened, MANAGE_REVISIONS, ManageRevisions(bits=4, action=REV_LIST), changed=0)
    root = ET.fromstring(read_zip(saved)[MAIN])
    p = root.find(f"{W}body/{W}p")
    assert text(p) == "Start alice_add bob_del"
    assert not list(root.iter(f"{W}ins")) and not list(root.iter(f"{W}del")) and not list(root.iter(f"{W}delText"))
    assert [e.get(f"{W}id") for e in p.findall(f"{W}bookmarkStart")] == ["5"]
    assert [e.get(f"{W}id") for e in p.findall(f"{W}bookmarkEnd")] == ["5"]
    assert any(t.get(SPACE) == "preserve" and t.text == " bob_del" for t in p.iter(f"{W}t"))

    # Verify author control-character rejection and tracked replacement author isolation.
    plain = clean_source('<x:p q:paraId="10000001"><x:r><x:t>payment due in 30 days</x:t></x:r></x:p>')
    with Book(lib, env, plain) as doc:
        bad_author = Replace(bits=1 << 3 | 1 << 4 | 1 << 9, old=string("30"), new=string("45"),
                             author=string("bad\nname"), track=TRI_YES)
        execute(doc, REPLACE, bad_author, expected=1001)
        assert doc.revision() == 0
        no_track = Replace(bits=1 << 3 | 1 << 4, old=string("30"), new=string("45"), author=string("Legal"))
        execute(doc, REPLACE, no_track, expected=1001)
        good_author = Replace(bits=1 << 3 | 1 << 4 | 1 << 9, old=string("30"), new=string("45"),
                              author=string("Legal Review"), track=TRI_YES)
        execute(doc, REPLACE, good_author, expected=0, changed=1)
        saved2 = doc.save()
    body2 = ET.fromstring(read_zip(saved2)[MAIN]).find(f"{W}body")
    assert {e.get(f"{W}author") for e in body2.iter(f"{W}del")} == {"Legal Review"}
    assert {e.get(f"{W}author") for e in body2.iter(f"{W}ins")} == {"Legal Review"}

    # Preserve unpaired bookmark marker inside dropped revision on accept_all.
    unpaired = clean_source(
        '<x:p q:paraId="10000001">'
        '<x:del x:id="7" x:author="Bob"><x:bookmarkStart x:id="99" x:name="KeepMe"/>'
        '<x:r><x:delText>removed</x:delText></x:r></x:del>'
        '<x:r><x:t>after</x:t></x:r><x:bookmarkEnd x:id="99"/></x:p>'
    )
    with Book(lib, env, unpaired) as doc:
        execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=4, action=REV_ACCEPT_ALL), changed=1)
        saved3 = doc.save()
    p3 = ET.fromstring(read_zip(saved3)[MAIN]).find(f"{W}body/{W}p")
    assert text(p3) == "after"
    assert [e.get(f"{W}id") for e in p3.findall(f"{W}bookmarkStart")] == ["99"]
    assert [e.get(f"{W}id") for e in p3.findall(f"{W}bookmarkEnd")] == ["99"]


def revision_preflight_and_conflicts(lib, env):
    body = (
        '<x:p>'
        '<x:ins x:id="1" x:author="A"><x:r><x:t>first</x:t></x:r></x:ins>'
        '<x:ins x:id="3" x:author="C"><x:ins x:id="2" x:author="B"><x:r><x:t>nested</x:t></x:r></x:ins></x:ins>'
        '<x:ins x:id="4" x:author="D"><x:r><x:t>dup1</x:t></x:r></x:ins>'
        '<x:del x:id="4" x:author="E"><x:r><x:delText>dup2</x:delText></x:r></x:del>'
        '</x:p>'
    )
    original = clean_source(body)
    with Book(lib, env, original) as doc:
        empty_buf, empty_sl = str_slice([])
        # Empty revision_ids, duplicates, conflicting flags.
        execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=6, action=REV_ACCEPT_SEL, revision_ids=empty_sl), expected=1001)
        dup_buf, dup_sl = str_slice(["1", "1"])
        execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=6, action=REV_REJECT_SEL, revision_ids=dup_sl), expected=1001)
        one_buf, one_sl = str_slice(["2"])
        execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=7, action=REV_ACCEPT_ONE, revision_id=string("1"), revision_ids=one_sl), expected=1001)
        execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=6, action=REV_REJECT_ALL, revision_ids=one_sl), expected=1001)
        # Missing ID -> 2001 (stale locator)
        miss_buf, miss_sl = str_slice(["1", "999"])
        execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=6, action=REV_ACCEPT_SEL, revision_ids=miss_sl), expected=2001)
        # Nested inner (2), outer (3), and ambiguous duplicate (4) -> 2005 (conflict)
        for bad_id in ("2", "3", "4"):
            b_buf, b_sl = str_slice(["1", bad_id])
            execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=6, action=REV_ACCEPT_SEL, revision_ids=b_sl), expected=2005)
            execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=6, action=REV_REJECT_SEL, revision_ids=b_sl), expected=2005)
        assert doc.revision() == 0 and read_zip(doc.save()) == read_zip(original)
        # Valid single accept succeeds.
        execute(doc, MANAGE_REVISIONS, ManageRevisions(bits=5, action=REV_ACCEPT_ONE, revision_id=string("1")), expected=0, changed=1)


def anchored_comments_and_threading(lib, env):
    body = (
        '<x:p q:paraId="20000001">'
        '<x:r><x:rPr><x:b/></x:rPr><x:t>Hello </x:t></x:r>'
        '<x:r><x:rPr><x:i/></x:rPr><x:t>Party A Corporation</x:t></x:r>'
        '</x:p>'
        '<x:p q:paraId="20000002"/>'
        '<x:p q:paraId="DEAD0001"><x:r><x:t>dup1</x:t></x:r></x:p>'
        '<x:p q:paraId="DEAD0001"><x:r><x:t>dup2</x:t></x:r></x:p>'
    )
    original = clean_source(body)
    with Book(lib, env, original) as doc:
        # Duplicate paraId -> 2005
        execute(doc, ADD_COMMENT, AddComment(block_id=string("DEAD0001"), text=string("nope")), expected=2005)
        # Quote mismatch -> 2001
        execute(doc, ADD_COMMENT, AddComment(
            bits=1 | 32 | 64, block_id=string("20000001"), quote=string("Wrong"),
            text=string("nope"), start_offset=6, end_offset=13,
        ), expected=2001)
        # Bad content hash -> 2001
        execute(doc, ADD_COMMENT, AddComment(
            bits=2, block_id=string("20000001"), expected_hash=string("0000000000000000"), text=string("nope"),
        ), expected=2001)
        # Unpaired offsets -> 1001
        execute(doc, ADD_COMMENT, AddComment(
            bits=32, block_id=string("20000001"), text=string("nope"), start_offset=0,
        ), expected=1001)
        # Valid cross-run mid-run split: "Party A" (6..13)
        execute(doc, ADD_COMMENT, AddComment(
            bits=1 | 4 | 8 | 16 | 32 | 64, block_id=string("20000001"), quote=string("Party A"),
            text=string("Verify party name"), author=string("Alice"), initials=string("AL"),
            timestamp_utc=string("2026-12-24T10:00:00Z"), start_offset=6, end_offset=13,
        ))
        # Overlap rejected by default (2005), allowed with allow_overlap=YES
        execute(doc, ADD_COMMENT, AddComment(
            bits=32 | 64, block_id=string("20000001"), text=string("overlap"),
            start_offset=8, end_offset=15,
        ), expected=2005)
        execute(doc, ADD_COMMENT, AddComment(
            bits=32 | 64 | 128, block_id=string("20000001"), text=string("nested ok"),
            start_offset=8, end_offset=15, allow_overlap=TRI_YES,
        ))
        # Empty paragraph whole-paragraph comment
        execute(doc, ADD_COMMENT, AddComment(block_id=string("20000002"), text=string("Blank note")))
        # Multi-level replies: 0 -> 3 -> 4
        execute(doc, MANAGE_COMMENTS, ManageComments(
            bits=1 | 2 | 4 | 8 | 16 | 32, action=CM_REPLY, comment_id=string("0"),
            text=string("Reply 1"), author=string("Bob"), initials=string("BO"),
            timestamp_utc=string("2026-12-24T10:05:00Z"),
        ))
        execute(doc, MANAGE_COMMENTS, ManageComments(
            bits=1 | 2 | 4 | 32, action=CM_REPLY, comment_id=string("3"),
            text=string("Reply 2"), author=string("Alice"),
        ))
        # Toggle done / resolve and edit while preserving w14:paraId
        execute(doc, MANAGE_COMMENTS, ManageComments(
            bits=1 | 32 | 64, action=CM_SET_DONE, comment_id=string("0"), done=TRI_YES,
        ))
        execute(doc, MANAGE_COMMENTS, ManageComments(
            bits=1 | 2 | 32, action=CM_EDIT, comment_id=string("0"), text=string("Verify party legal name"),
        ))
        execute_list(doc, MANAGE_COMMENTS, ManageComments(bits=32, action=CM_LIST), changed=5)
        # Deleting parent with active reply must fail with 2005
        execute(doc, MANAGE_COMMENTS, ManageComments(bits=1 | 32, action=CM_DELETE, comment_id=string("0")), expected=2005)
        # Deleting leaf reply 4 succeeds and removes its markers & extension entries
        execute(doc, MANAGE_COMMENTS, ManageComments(bits=1 | 32, action=CM_DELETE, comment_id=string("4")))
        execute_list(doc, MANAGE_COMMENTS, ManageComments(bits=32, action=CM_LIST), changed=4)
        assert_valid_zero(lib, doc)
        saved = doc.save()
    parts = read_zip(saved)
    doc_xml = ET.fromstring(parts[MAIN])
    p0 = doc_xml.find(f"{W}body/{W}p")
    assert text(p0) == "Hello Party A Corporation"
    assert [e.get(f"{W}id") for e in doc_xml.iter(f"{W}commentReference") if e.get(f"{W}id") == "4"] == []
    cm_xml = ET.fromstring(parts["word/comments.xml"])
    assert len(list(cm_xml.findall(f"{W}comment"))) == 4
    c0 = next(c for c in cm_xml.findall(f"{W}comment") if c.get(f"{W}id") == "0")
    assert text(c0) == "Verify party legal name"
    c0_pid = c0.find(f"{W}p").get(PID)
    assert c0_pid
    ex_xml = ET.fromstring(parts["word/commentsExtended.xml"])
    ex_by_pid = {e.get(f"{{{W15}}}paraId"): e for e in ex_xml.findall(f"{{{W15}}}commentEx")}
    assert len(ex_by_pid) == 4
    assert ex_by_pid[c0_pid].get(f"{{{W15}}}done") == "1"
    c3_pid = next(c for c in cm_xml.findall(f"{W}comment") if c.get(f"{W}id") == "3").find(f"{W}p").get(PID)
    assert ex_by_pid[c3_pid].get(f"{{{W15}}}paraIdParent") == c0_pid
    cid_xml = ET.fromstring(parts["word/commentsIds.xml"])
    assert len(list(cid_xml.findall(f"{{{W16CID}}}commentId"))) == 4
    cex_xml = ET.fromstring(parts["word/commentsExtensible.xml"])
    assert len(list(cex_xml.findall(f"{{{W16CEX}}}commentExtensible"))) == 4


def office2021_w16cex_document_tasks_and_t09(lib, env):
    vba_blob = b"VBA\x00\x01\x02PAYLOAD"
    png_blob = b"\x89PNG\r\n\x1a\n" + b"\x00" * 16
    pre_cex = (
        f'<w16cex:commentsExtensible xmlns:w16cex="{W16CEX}">'
        '<w16cex:commentExtensible w16cex:durableId="00000001"/>'
        '</w16cex:commentsExtensible>'
    )
    extra_parts = {
        "word/vbaProject.bin": vba_blob,
        "word/media/pixel.png": png_blob,
        "word/commentsExtensible.xml": pre_cex,
    }
    extra_rels = (
        '<Relationship Id="rVba" Type="http://schemas.microsoft.com/office/2006/relationships/vbaProject" Target="vbaProject.bin"/>'
        '<Relationship Id="rCex" Type="http://schemas.microsoft.com/office/2018/08/relationships/commentsExtensible" Target="commentsExtensible.xml"/>'
        '<Relationship Id="rImg" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="media/pixel.png"/>'
    )
    extra_types = (
        '<Override PartName="/word/vbaProject.bin" ContentType="application/vnd.ms-office.vbaProject"/>'
        '<Override PartName="/word/commentsExtensible.xml" ContentType="application/vnd.ms-word.commentsExtensible+xml"/>'
    )
    original = clean_source(
        '<x:p q:paraId="30000001"><x:r><x:t>Review budget line item.</x:t></x:r></x:p>',
        extra_parts=extra_parts, extra_rels=extra_rels, extra_types=extra_types,
    )
    with Book(lib, env, original) as doc:
        execute(doc, ADD_COMMENT, AddComment(
            bits=4 | 16, block_id=string("30000001"), text=string("Please approve."),
            author=string("Alice"), timestamp_utc=string("2026-12-24T12:00:00Z"),
        ))
        execute(doc, ADD_TASK, AddTask(
            bits=1, comment_id=string("0"), assignee=string("Bob"),
            due_utc=string("2026-12-30T18:00:00Z"),
        ))
        # Reject deleting a comment referenced by a task anchor.
        execute(doc, MANAGE_COMMENTS, ManageComments(bits=1 | 32, action=CM_DELETE, comment_id=string("0")), expected=2005)
        # Reassign and mark task done.
        execute(doc, UPDATE_TASK, UpdateTask(
            bits=1, task_id=string("{12345678-1234-5678-9ABC-000000000001}"),
            assignee=string("Carol"), done=TRI_YES,
        ))
        # Missing task -> 2001
        execute(doc, UPDATE_TASK, UpdateTask(
            task_id=string("{99999999-9999-9999-9999-999999999999}"), done=TRI_NO,
        ), expected=2001)
        assert_valid_zero(lib, doc)
        saved = doc.save()
    parts = read_zip(saved)
    # T09: untouched binary parts and custom ContentType override remain byte-identical.
    assert parts["word/vbaProject.bin"] == vba_blob
    assert parts["word/media/pixel.png"] == png_blob
    assert b"application/vnd.ms-word.commentsExtensible+xml" in parts["[Content_Types].xml"]
    # Verify Office 2021 durableId linkage: w16cid -> w16cex -> t:Tasks/t:Task/t:Anchor/t:Comment/@id
    cid_xml = ET.fromstring(parts["word/commentsIds.xml"])
    entry = cid_xml.find(f"{{{W16CID}}}commentId")
    durable_hex = entry.get(f"{{{W16CID}}}durableId")
    assert durable_hex != "00000001"  # Must avoid colliding with pre-existing entry!
    cex_xml = ET.fromstring(parts["word/commentsExtensible.xml"])
    durables = [e.get(f"{{{W16CEX}}}durableId") for e in cex_xml.findall(f"{{{W16CEX}}}commentExtensible")]
    assert "00000001" in durables and durable_hex in durables
    tasks_xml = ET.fromstring(parts["word/tasks.xml"])
    task = tasks_xml.find(f"{{{DT}}}Task")
    assert GUID_RE.match(task.get("id"))
    anchor = task.find(f"{{{DT}}}Anchor/{{{DT}}}Comment")
    assert anchor.get("id") == str(int(durable_hex, 16))
    events = task.findall(f"{{{DT}}}History/{{{DT}}}Event")
    assert len(events) == 6  # Create, Assign, Schedule, UnassignAll, Assign, Progress
    for ev in events:
        assert GUID_RE.match(ev.get("id"))
    assert events[2].find(f"{{{DT}}}Schedule").get("dueDate") == "2026-12-30T18:00:00Z"
    assert events[-1].find(f"{{{DT}}}Progress").get("percentComplete") == "100"


def track_revisions_and_document_protection(lib, env):
    existing_settings = (
        f'<w:settings xmlns:w="{WORD}">'
        '<w:hideSpellingErrors/>'
        '<w:documentProtection w:edit="comments" w:enforcement="0"/>'
        '<w:evenAndOddHeaders/>'
        '</w:settings>'
    )
    original = clean_source('<x:p><x:r><x:t>Protected content</x:t></x:r></x:p>', settings=existing_settings)
    with Book(lib, env, original) as doc:
        execute(doc, SET_TRACK, SetTrackRevisions(enabled=TRI_YES))
        # Idempotent re-enable -> changed=0, revision unchanged.
        execute(doc, SET_TRACK, SetTrackRevisions(enabled=TRI_YES), changed=0)
        execute(doc, PROTECT_DOC, ProtectDoc(bits=1 | 2 | 4, kind=string("forms"), enforce=TRI_YES, allow_formatting=TRI_YES))
        execute(doc, PROTECT_DOC, ProtectDoc(bits=1, kind=string("bogus_mode")), expected=1001)
        assert_valid_zero(lib, doc)
        saved = doc.save()
    settings = ET.fromstring(read_zip(saved)["word/settings.xml"])
    tags = [e.tag.split("}")[-1] for e in settings]
    assert tags == ["hideSpellingErrors", "trackRevisions", "documentProtection", "evenAndOddHeaders"]
    prot = settings.find(f"{W}documentProtection")
    assert prot.get(f"{W}edit") == "forms" and prot.get(f"{W}enforcement") == "1" and prot.get(f"{W}formatting") == "1"
    with Book(lib, env, saved) as doc:
        execute(doc, SET_TRACK, SetTrackRevisions(enabled=TRI_NO))
        execute(doc, SET_TRACK, SetTrackRevisions(enabled=TRI_NO), changed=0)
        assert_valid_zero(lib, doc)
        saved2 = doc.save()
    settings2 = ET.fromstring(read_zip(saved2)["word/settings.xml"])
    assert [e.tag.split("}")[-1] for e in settings2] == ["hideSpellingErrors", "documentProtection", "evenAndOddHeaders"]
    doc_xml = ET.fromstring(read_zip(saved2)[MAIN])
    assert not list(doc_xml.iter(f"{W}ins")) and not list(doc_xml.iter(f"{W}del"))


def transactions_cancel_replay_and_strict(lib, env):
    original = clean_source('<x:p q:paraId="50000001"><x:r><x:t>Cancel and snapshot test</x:t></x:r></x:p>')
    with Book(lib, env, original) as doc, pinned(doc) as old_view:
        handle, receipt = H(), Edit()
        assert not lib.openxml_cancel_create(env, C.byref(handle))
        assert not lib.openxml_cancel_request(handle)
        req = AddComment(block_id=string("50000001"), text=string("cancelled"))
        req.size = C.sizeof(req)
        try:
            assert lib.openxml_cmd_exec_cancelable(doc.doc, None, ADD_COMMENT, C.byref(req),
                                                   C.byref(receipt), None, handle) == 4001
        finally:
            lib.openxml_cancel_release(handle)
        assert doc.revision() == 0 and read_zip(doc.save()) == read_zip(original)
        execute(doc, ADD_COMMENT, req)
        # Pinned read view must remain isolated from subsequent comment mutations.
        lease = H()
        doc_uri = string(MAIN)
        assert not lib.openxml_view_part(old_view, C.byref(doc_uri), C.byref(lease), None)
        ptr, n = H(), U()
        assert not lib.openxml_blob_data(lease, C.byref(ptr), C.byref(n))
        old_xml = C.string_at(ptr, n.value)
        lib.openxml_blob_release(lease)
        assert b"commentRangeStart" not in old_xml
        cm_uri = string("word/comments.xml")
        assert lib.openxml_view_part(old_view, C.byref(cm_uri), C.byref(lease), None) == 2001

    # Strict OOXML namespace round-trip.
    parts = {
        "[Content_Types].xml": (
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Default Extension="xml" ContentType="application/xml"/>'
            '<Override PartName="/word/document.xml" '
            'ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>'
            '</Types>'
        ).encode(),
        "_rels/.rels": (
            f'<Relationships xmlns="{STRICT_PKGREL}">'
            f'<Relationship Id="rId1" Type="{STRICT_REL}/officeDocument" Target="word/document.xml"/>'
            '</Relationships>'
        ).encode(),
        "word/document.xml": (
            f'<w:document xmlns:w="{STRICT_W}" xmlns:w14="{W14}">'
            '<w:body><w:p w14:paraId="60000001"><w:r><w:t>Strict review</w:t></w:r></w:p>'
            '<w:sectPr/></w:body></w:document>'
        ).encode(),
    }
    strict_doc = make(parts.items())
    with Book(lib, env, strict_doc) as doc:
        execute(doc, ADD_COMMENT, AddComment(block_id=string("60000001"), text=string("Strict note")))
        execute(doc, SET_TRACK, SetTrackRevisions(enabled=TRI_YES))
        saved = doc.save()
    saved_parts = read_zip(saved)
    assert f"{STRICT_REL}/comments".encode() in saved_parts["word/_rels/document.xml.rels"]
    assert f"{STRICT_W}".encode() in saved_parts["word/comments.xml"]
    assert f"{STRICT_W}".encode() in saved_parts["word/settings.xml"]


def main():
    lib = C.CDLL(sys.argv[1])
    lib.openxml_env_create.argtypes = [H, C.POINTER(H)]
    lib.openxml_env_destroy.argtypes = [H]
    lib.openxml_cancel_create.argtypes = [H, C.POINTER(H)]
    lib.openxml_cancel_request.argtypes = [H]
    lib.openxml_cancel_release.argtypes = [H]
    lib.openxml_cmd_exec_cancelable.argtypes = [H, H, C.c_uint32, H, H, H, H]
    lib.openxml_doc_validate.argtypes = [H, H, H, H, C.c_uint32, H]
    lib.openxml_view_part.argtypes = [H, C.POINTER(String), C.POINTER(H), H]
    lib.openxml_blob_data.argtypes = [H, C.POINTER(H), C.POINTER(U)]
    lib.openxml_blob_release.argtypes = [H]
    env = H()
    assert not lib.openxml_env_create(None, C.byref(env))
    try:
        two_author_revisions_and_markers(lib, env)
        revision_preflight_and_conflicts(lib, env)
        anchored_comments_and_threading(lib, env)
        office2021_w16cex_document_tasks_and_t09(lib, env)
        track_revisions_and_document_protection(lib, env)
        transactions_cancel_replay_and_strict(lib, env)
    finally:
        assert not lib.openxml_env_destroy(env)
    print("word_review: 6/6 scenarios passed")


if __name__ == "__main__":
    main()
