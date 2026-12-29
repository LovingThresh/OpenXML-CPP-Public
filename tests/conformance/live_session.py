"""Python ctypes conformance suite for the live host session bridge."""
import ctypes as C
from pathlib import Path
import sys
from xml.etree import ElementTree as ET

H = C.c_void_p
P = C.POINTER(H)
U64 = C.c_uint64
U32 = C.c_uint32
U16 = C.c_uint16
U8 = C.c_uint8
I32 = C.c_int32

OPENXML_OK = 0
OPENXML_ERR_READ_ONLY = 1007
OPENXML_ERR_STALE_LOCATOR = 2001
OPENXML_ERR_DOC_DETACHED = 2002
OPENXML_ERR_HOST_FENCE_CONFLICT = 2003
OPENXML_ERR_TX_CONFLICT = 2005
OPENXML_SESSION_FRAGMENT = 1
OPENXML_SESSION_PACKAGE = 0
OPENXML_LIVE_HOST_KIND_OFFICE_JS = 1
OPENXML_LIVE_HOST_KIND_WPS_JSAPI = 2
OPENXML_LIVE_PATCH_KIND_NONE = 0
OPENXML_LIVE_PATCH_KIND_REPLACE_FRAGMENT_FLAT_OPC = 1
OPENXML_LIVE_PATCH_KIND_REPLACE_XML_PARTS = 2
OPENXML_SESSION_PERM_READ = 1 << 0
OPENXML_SESSION_PERM_WRITE = 1 << 1
OPENXML_SESSION_PERM_STAGE = 1 << 2
OPENXML_SESSION_PERM_RAW_XML = 1 << 3
OPENXML_SESSION_PERM_ALL = 0x1F
OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML = 0x04020005
OPENXML_OP_PACKAGE_LIVE_PATCH_INTENT = 0x04050001
W_NS = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
PKG_NS = "http://schemas.microsoft.com/office/2006/xmlPackage"


class Hdr(C.Structure):
    _fields_ = [("struct_size", U32), ("abi_minor", U16), ("flags", U16)]


class Str(C.Structure):
    _fields_ = [("ptr", C.c_char_p), ("byte_len", U32), ("reserved", U32)]


class Slice(C.Structure):
    _fields_ = [("ptr", H), ("len", U32), ("elem_stride", U32)]


class SessionOptions(C.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", U64 * 2),
        ("host_revision_token", Str),
        ("target_part_uri", Str),
        ("event_callback", H),
        ("event_context", H),
        ("host_kind", U32),
        ("session_perms", U32),
        ("host_perms", U32),
        ("reserved", U32),
    ]


class HostFence(C.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", U64 * 2),
        ("canonical_range_sha256", Str),
        ("host_revision_token", Str),
        ("expected_revision", U64),
        ("host_perms", U32),
        ("reserved", U32),
    ]


class SessionInfo(C.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", U64 * 2),
        ("doc_revision", U64),
        ("base_revision", U64),
        ("attach_mode", U32),
        ("host_kind", U32),
        ("doc_session", U32),
        ("doc_perms", U32),
        ("session_perms", U32),
        ("host_perms", U32),
        ("effective_perms", U32),
        ("detached", U8),
        ("has_host_token", U8),
        ("reserved_flags", U16),
    ]


class LivePatchInfo(C.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", U64 * 2),
        ("base_revision", U64),
        ("target_revision", U64),
        ("payload_bytes", U64),
        ("patch_kind", U32),
        ("change_scope", U32),
        ("changed_part_count", U32),
        ("fence_verified", U32),
    ]


class EditReceipt(C.Structure):
    _fields_ = [("revision", U64), ("processed", U64), ("status", U64)]


class CmdWritePartXml(C.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", U64 * 2),
        ("part_uri", Str),
        ("xml", Str),
        ("expected_sha256", Str),
        ("allow_opc_metadata", U8),
        ("validate", U8),
        ("_reserved_tail", U8 * 6),
    ]


class CmdPatchIntent(C.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", U64 * 2),
        ("host_token", Str),
        ("expected_revision", U64),
        ("selection_hash", Str),
    ]


class ValueNode(C.Structure):
    _fields_ = [
        ("integer_value", C.c_int64),
        ("number_value", C.c_double),
        ("parent_idx", U32),
        ("key_offset", U32),
        ("key_len", U32),
        ("text_offset", U32),
        ("text_len", U32),
        ("kind", U8),
        ("reserved", U8),
        ("flags", U16),
    ]


class ResultView(C.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", U64 * 2),
        ("revision", U64),
        ("nodes", Slice),
        ("utf8_pool", Str),
    ]


def cstr(text: bytes) -> Str:
    return Str(text, len(text), 0)


def make_flat_docx(text: str, color: str = "112233") -> bytes:
    return (
        '<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage">'
        '<pkg:part pkg:name="/_rels/.rels" pkg:contentType="application/vnd.openxmlformats-package.relationships+xml"><pkg:xmlData>'
        '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
        '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>'
        '</Relationships></pkg:xmlData></pkg:part>'
        '<pkg:part pkg:name="/word/document.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"><pkg:xmlData>'
        f'<w:document xmlns:w="{W_NS}"><w:body><w:p><w:r><w:rPr><w:color w:val="{color}"/></w:rPr>'
        f'<w:t>{text}</w:t></w:r></w:p></w:body></w:document>'
        '</pkg:xmlData></pkg:part></pkg:package>'
    ).encode("utf-8")


def decode_top_level_tree(view_ptr) -> dict:
    rv = C.cast(view_ptr, C.POINTER(ResultView)).contents
    pool = C.string_at(rv.utf8_pool.ptr, rv.utf8_pool.byte_len)
    out = {}
    for i in range(rv.nodes.len):
        node = C.cast(rv.nodes.ptr + i * rv.nodes.elem_stride, C.POINTER(ValueNode)).contents
        if node.parent_idx != 0:
            continue
        key = pool[node.key_offset : node.key_offset + node.key_len].decode("utf-8")
        if node.kind == 2:
            out[key] = pool[node.text_offset : node.text_offset + node.text_len].decode("utf-8")
        elif node.kind == 3:
            out[key] = node.integer_value
        elif node.kind == 5:
            out[key] = bool(node.integer_value)
    return out


def assert_zero_budgets(lib, env):
    used, limit = U64(), U64()
    for i in range(7):
        assert lib.openxml_env_budget(env, i, C.byref(used), C.byref(limit)) == OPENXML_OK
        assert used.value == 0, f"budget account {i} leaked {used.value} bytes"


def run(library: Path):
    lib = C.CDLL(str(library.resolve()))
    lib.openxml_env_create.argtypes = [H, P]
    lib.openxml_env_destroy.argtypes = [H]
    lib.openxml_env_budget.argtypes = [H, U32, C.POINTER(U64), C.POINTER(U64)]
    lib.openxml_doc_open_flat.argtypes = [H, C.c_char_p, U64, U32, H, P]
    lib.openxml_doc_save_zip.argtypes = [H, P, H]
    lib.openxml_doc_open_zip.argtypes = [H, C.c_char_p, U64, H, P]
    lib.openxml_doc_release.argtypes = [H]
    lib.openxml_view_acquire.argtypes = [H, P]
    lib.openxml_view_release.argtypes = [H]
    lib.openxml_view_exec.argtypes = [H, U32, H, P, P]
    lib.openxml_result_as_value.argtypes = [H]
    lib.openxml_result_as_value.restype = H
    lib.openxml_result_release.argtypes = [H]
    lib.openxml_blob_data.argtypes = [H, P, C.POINTER(U64)]
    lib.openxml_blob_release.argtypes = [H]
    lib.openxml_session_take.argtypes = [H, C.POINTER(SessionOptions), P]
    lib.openxml_session_attach.argtypes = [H, C.POINTER(SessionOptions), P]
    lib.openxml_session_detach.argtypes = [H]
    lib.openxml_session_release.argtypes = [H]
    lib.openxml_session_info.argtypes = [H, C.POINTER(SessionInfo)]
    lib.openxml_session_canonical_sha256.argtypes = [H, C.c_char_p, U32]
    lib.openxml_session_check_fence.argtypes = [H, C.POINTER(HostFence)]
    lib.openxml_session_cmd_exec.argtypes = [H, C.POINTER(HostFence), U32, H, H, P, H]
    lib.openxml_session_publish_patch.argtypes = [H, C.POINTER(HostFence), H, H, C.POINTER(LivePatchInfo), P, P, P, H]
    lib.openxml_session_restrict_perms.argtypes = [H, U32]
    lib.openxml_tx_begin.argtypes = [H, H, P]

    env = H()
    assert lib.openxml_env_create(None, C.byref(env)) == OPENXML_OK

    # 1) Office.js fragment Take + edit + Flat OPC patch verification.
    flat = make_flat_docx("Python Live Clause")
    doc = H()
    assert lib.openxml_doc_open_flat(env, flat, len(flat), OPENXML_SESSION_FRAGMENT, None, C.byref(doc)) == OPENXML_OK
    opts = SessionOptions()
    opts.hdr.struct_size = C.sizeof(opts)
    opts.present_bits[0] = (1 << 0) | (1 << 4)
    opts.host_revision_token = cstr(b"py-ojs-1")
    opts.host_kind = OPENXML_LIVE_HOST_KIND_OFFICE_JS
    session = H()
    assert lib.openxml_session_take(doc, C.byref(opts), C.byref(session)) == OPENXML_OK

    # Old doc handle must reject writes after Take.
    tx = H()
    assert lib.openxml_tx_begin(doc, None, C.byref(tx)) == OPENXML_ERR_STALE_LOCATOR

    sha_buf = C.create_string_buffer(65)
    assert lib.openxml_session_canonical_sha256(session, sha_buf, 65) == OPENXML_OK
    sha0 = sha_buf.value
    assert len(sha0) == 64

    bad_fence = HostFence()
    bad_fence.hdr.struct_size = C.sizeof(bad_fence)
    bad_fence.present_bits[0] = 1 << 0
    bad_fence.canonical_range_sha256 = cstr(b"0" * 64)
    bad_fence.host_revision_token = cstr(b"py-ojs-1")
    assert lib.openxml_session_check_fence(session, C.byref(bad_fence)) == OPENXML_ERR_HOST_FENCE_CONFLICT

    fence = HostFence()
    fence.hdr.struct_size = C.sizeof(fence)
    fence.present_bits[0] = (1 << 0) | (1 << 1)
    fence.canonical_range_sha256 = cstr(sha0)
    fence.host_revision_token = cstr(b"py-ojs-1")
    fence.expected_revision = 0
    assert lib.openxml_session_check_fence(session, C.byref(fence)) == OPENXML_OK

    updated_doc_xml = (
        f'<w:document xmlns:w="{W_NS}"><w:body><w:p><w:r><w:rPr><w:color w:val="224488"/></w:rPr>'
        '<w:t>Python Live Updated</w:t></w:r></w:p></w:body></w:document>'
    ).encode("utf-8")
    write_cmd = CmdWritePartXml()
    write_cmd.hdr.struct_size = C.sizeof(write_cmd)
    write_cmd.part_uri = cstr(b"word/document.xml")
    write_cmd.xml = cstr(updated_doc_xml)
    rec = EditReceipt()
    assert lib.openxml_session_cmd_exec(
        session, C.byref(fence), OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML,
        C.byref(write_cmd), C.byref(rec), None, None
    ) == OPENXML_OK
    assert rec.revision == 1

    fence.expected_revision = 1
    pinfo = LivePatchInfo()
    pinfo.hdr.struct_size = C.sizeof(pinfo)
    payload, intent = H(), H()
    assert lib.openxml_session_publish_patch(
        session, C.byref(fence), None, None, C.byref(pinfo),
        C.byref(payload), C.byref(intent), None, None
    ) == OPENXML_OK
    assert pinfo.patch_kind == OPENXML_LIVE_PATCH_KIND_REPLACE_FRAGMENT_FLAT_OPC
    addr, length = H(), U64()
    assert lib.openxml_blob_data(payload, C.byref(addr), C.byref(length)) == OPENXML_OK
    out_flat = C.string_at(addr, length.value)
    root = ET.fromstring(out_flat)
    assert root.tag == f"{{{PKG_NS}}}package"
    assert b"Python Live Updated" in out_flat
    meta = decode_top_level_tree(lib.openxml_result_as_value(intent))
    assert meta["patch_kind"] == "replace_fragment_flat_opc"
    assert meta["target_revision"] == 1
    lib.openxml_blob_release(payload)
    lib.openxml_result_release(intent)

    # Restricting perms blocks subsequent edits.
    assert lib.openxml_session_restrict_perms(session, OPENXML_SESSION_PERM_READ) == OPENXML_OK
    assert lib.openxml_session_cmd_exec(
        session, C.byref(fence), OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML,
        C.byref(write_cmd), C.byref(rec), None, None
    ) == OPENXML_ERR_READ_ONLY

    assert lib.openxml_session_detach(session) == OPENXML_OK
    lib.openxml_session_release(session)

    # 2) Weak Attach + doc release + package.live.patch_intent op.
    doc2 = H()
    assert lib.openxml_doc_open_flat(env, flat, len(flat), OPENXML_SESSION_FRAGMENT, None, C.byref(doc2)) == OPENXML_OK
    zlease = H()
    assert lib.openxml_doc_save_zip(doc2, C.byref(zlease), None) == OPENXML_OK
    zaddr, zlen = H(), U64()
    assert lib.openxml_blob_data(zlease, C.byref(zaddr), C.byref(zlen)) == OPENXML_OK
    zip_bytes = C.string_at(zaddr, zlen.value)
    lib.openxml_blob_release(zlease)
    lib.openxml_doc_release(doc2)

    zdoc = H()
    assert lib.openxml_doc_open_zip(env, zip_bytes, len(zip_bytes), None, C.byref(zdoc)) == OPENXML_OK
    wopts = SessionOptions()
    wopts.hdr.struct_size = C.sizeof(wopts)
    wopts.present_bits[0] = 1 << 4
    wopts.host_kind = OPENXML_LIVE_HOST_KIND_WPS_JSAPI
    wsession = H()
    assert lib.openxml_session_attach(zdoc, C.byref(wopts), C.byref(wsession)) == OPENXML_OK
    assert lib.openxml_session_canonical_sha256(wsession, sha_buf, 65) == OPENXML_OK
    zsha = sha_buf.value

    view = H()
    assert lib.openxml_view_acquire(zdoc, C.byref(view)) == OPENXML_OK
    icmd = CmdPatchIntent()
    icmd.hdr.struct_size = C.sizeof(icmd)
    icmd.present_bits[0] = 1 << 0
    icmd.host_token = cstr(b"wps-token")
    icmd.expected_revision = 0
    icmd.selection_hash = cstr(zsha)
    ires = H()
    assert lib.openxml_view_exec(view, OPENXML_OP_PACKAGE_LIVE_PATCH_INTENT, C.byref(icmd), C.byref(ires), None) == OPENXML_OK
    imeta = decode_top_level_tree(lib.openxml_result_as_value(ires))
    assert imeta["patch_kind"] == "none"
    assert imeta["target_canonical_sha256"] == zsha.decode("ascii")
    lib.openxml_result_release(ires)
    lib.openxml_view_release(view)

    # Releasing doc under weak attach cleanly transitions session to detached.
    lib.openxml_doc_release(zdoc)
    sinfo = SessionInfo()
    sinfo.hdr.struct_size = C.sizeof(sinfo)
    assert lib.openxml_session_info(wsession, C.byref(sinfo)) == OPENXML_OK
    assert sinfo.detached == 1
    assert lib.openxml_session_canonical_sha256(wsession, sha_buf, 65) == OPENXML_ERR_DOC_DETACHED
    lib.openxml_session_release(wsession)

    assert_zero_budgets(lib, env)
    assert lib.openxml_env_destroy(env) == OPENXML_OK
    print("live_session conformance OK")


if __name__ == "__main__":
    run(Path(sys.argv[1]))
