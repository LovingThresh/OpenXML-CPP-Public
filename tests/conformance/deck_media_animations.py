"""End-to-end ctypes conformance test for PresentationML AV media, animations, transitions, and dangling-spid pruning."""
from __future__ import annotations

import ctypes
import io
from pathlib import Path
import sys
import xml.etree.ElementTree as ET
import zipfile


OPENXML_OK = 0
OPENXML_ERR_STALE_LOCATOR = 2001
OPENXML_TRIBOOL_YES = 2

OP_PACKAGE_ADD_IMAGE_RESOURCE = 0x04030001
OP_DECK_ADD_AV_MEDIA = 0x0305000B
OP_DECK_SET_TRANSITION = 0x03060002
OP_DECK_ADD_ANIMATION = 0x03060003
OP_DECK_INSPECT_ANIMATIONS = 0x03060005
OP_DECK_REMOVE_ANIMATION = 0x03060006
OP_DECK_DELETE_SHAPE = 0x03030005

MEDIA_AUDIO = 0
MEDIA_VIDEO = 1

NS_P = "http://schemas.openxmlformats.org/presentationml/2006/main"
NS_A = "http://schemas.openxmlformats.org/drawingml/2006/main"
NS_P14 = "http://schemas.microsoft.com/office/powerpoint/2010/main"
NS_CT = "http://schemas.openxmlformats.org/package/2006/content-types"


class Str(ctypes.Structure):
    _fields_ = [("ptr", ctypes.c_void_p), ("byte_len", ctypes.c_uint32), ("reserved", ctypes.c_uint32)]


class Hdr(ctypes.Structure):
    _fields_ = [("struct_size", ctypes.c_uint32), ("abi_minor", ctypes.c_uint16), ("flags", ctypes.c_uint16)]


class Slice(ctypes.Structure):
    _fields_ = [("ptr", ctypes.c_void_p), ("len", ctypes.c_uint32), ("elem_stride", ctypes.c_uint32)]


class ValReport(ctypes.Structure):
    _fields_ = [
        ("historical", ctypes.c_uint64),
        ("current", ctypes.c_uint64),
        ("introduced", ctypes.c_uint64),
        ("reported", ctypes.c_uint32),
        ("truncated", ctypes.c_uint32),
    ]


class EditReceipt(ctypes.Structure):
    _fields_ = [("revision", ctypes.c_uint64), ("changed", ctypes.c_uint32), ("reserved", ctypes.c_uint32)]


class Bounds(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("left_emu", ctypes.c_int64),
        ("top_emu", ctypes.c_int64),
        ("width_emu", ctypes.c_int64),
        ("height_emu", ctypes.c_int64),
    ]


class CmdAddImageResource(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("data", Slice),
        ("path", Str),
        ("mime_type", Str),
        ("name", Str),
    ]


class CmdAddAvMedia(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("slide_locator", Str),
        ("data", Slice),
        ("path", Str),
        ("poster_source_resource", Str),
        ("extension", Str),
        ("content_type", Str),
        ("name", Str),
        ("alt_text", Str),
        ("bounds", ctypes.POINTER(Bounds)),
        ("volume_pct100k", ctypes.c_int32),
        ("reserved0", ctypes.c_uint32),
        ("media_kind", ctypes.c_uint8),
        ("auto_play", ctypes.c_uint8),
        ("loop", ctypes.c_uint8),
        ("muted", ctypes.c_uint8),
        ("full_screen", ctypes.c_uint8),
        ("show_when_stopped", ctypes.c_uint8),
        ("reserved", ctypes.c_uint16),
    ]


class CmdSetTransition(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("slide_locator", Str),
        ("kind", Str),
        ("speed", Str),
        ("direction", Str),
        ("duration_ms", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]


class CmdAddAnimation(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("slide_locator", Str),
        ("shape_locator", Str),
        ("category", Str),
        ("effect", Str),
        ("trigger", Str),
        ("duration_ms", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]


class CmdInspectAnimations(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("slide_locator", Str),
        ("shape_locator", Str),
    ]


class CmdRemoveAnimation(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("slide_locator", Str),
        ("shape_locator", Str),
        ("node_id", ctypes.c_uint32),
        ("clear_all", ctypes.c_uint8),
        ("remove_transition", ctypes.c_uint8),
        ("reserved", ctypes.c_uint16),
    ]


class CmdDeleteShape(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("shape_locator", Str),
    ]


def _make_str(text: str, keep: list[object]) -> Str:
    raw = text.encode("utf-8")
    buf = ctypes.create_string_buffer(raw, len(raw) or 1)
    keep.append(buf)
    return Str(ctypes.addressof(buf), len(raw), 0)


def _make_bytes(data: bytes, keep: list[object]) -> Slice:
    buf = ctypes.create_string_buffer(data, len(data) or 1)
    keep.append(buf)
    return Slice(ctypes.addressof(buf), len(data), 1)


def _sample_png() -> bytes:
    return bytes([
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x02, 0x00, 0x00, 0x00, 0x90, 0x77, 0x53,
        0xDE, 0x00, 0x00, 0x00, 0x0C, 0x49, 0x44, 0x41, 0x54, 0x08, 0xD7, 0x63, 0x60, 0x60, 0xF8, 0x0F,
        0x00, 0x01, 0x04, 0x01, 0x00, 0x1B, 0x20, 0x5E, 0x97, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E,
        0x44, 0xAE, 0x42, 0x60, 0x82,
    ])


def _make_pptx() -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("[Content_Types].xml", """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
  <Default Extension="xml" ContentType="application/xml"/>
  <Default Extension="png" ContentType="image/png"/>
  <Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>
  <Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/>
  <Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>
  <Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>
  <Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>
</Types>""")
        zf.writestr("_rels/.rels", """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/>
</Relationships>""")
        zf.writestr("ppt/presentation.xml", """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
  <p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/></p:sldMasterIdLst>
  <p:sldIdLst><p:sldId id="256" r:id="rId2"/></p:sldIdLst>
  <p:sldSz cx="12192000" cy="6858000"/>
  <p:notesSz cx="6858000" cy="9144000"/>
</p:presentation>""")
        zf.writestr("ppt/_rels/presentation.xml.rels", """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/>
  <Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/>
</Relationships>""")
        zf.writestr("ppt/theme/theme1.xml", """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<a:theme xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" name="Office">
  <a:themeElements>
    <a:clrScheme name="Office">
      <a:dk1><a:srgbClr val="000000"/></a:dk1><a:lt1><a:srgbClr val="FFFFFF"/></a:lt1>
      <a:dk2><a:srgbClr val="44546A"/></a:dk2><a:lt2><a:srgbClr val="E7E6E6"/></a:lt2>
      <a:accent1><a:srgbClr val="4472C4"/></a:accent1><a:accent2><a:srgbClr val="ED7D31"/></a:accent2>
      <a:accent3><a:srgbClr val="A5A5A5"/></a:accent3><a:accent4><a:srgbClr val="FFC000"/></a:accent4>
      <a:accent5><a:srgbClr val="5B9BD5"/></a:accent5><a:accent6><a:srgbClr val="70AD47"/></a:accent6>
      <a:hlink><a:srgbClr val="0563C1"/></a:hlink><a:folHlink><a:srgbClr val="954F72"/></a:folHlink>
    </a:clrScheme>
    <a:fontScheme name="Office"><a:majorFont><a:latin typeface="Calibri"/><a:ea typeface=""/><a:cs typeface=""/></a:majorFont><a:minorFont><a:latin typeface="Calibri"/><a:ea typeface=""/><a:cs typeface=""/></a:minorFont></a:fontScheme>
    <a:fmtScheme name="Office"><a:fillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:fillStyleLst><a:lnStyleLst><a:ln w="6350"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln></a:lnStyleLst><a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst><a:bgFillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:bgFillStyleLst></a:fmtScheme>
  </a:themeElements>
</a:theme>""")
        zf.writestr("ppt/slideMasters/slideMaster1.xml", """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sldMaster xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
  <p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld>
  <p:clrMap bg1="lt1" tx1="dk1" bg2="lt2" tx2="dk2" accent1="accent1" accent2="accent2" accent3="accent3" accent4="accent4" accent5="accent5" accent6="accent6" hlink="hlink" folHlink="folHlink"/>
  <p:sldLayoutIdLst><p:sldLayoutId id="2147483649" r:id="rId1"/></p:sldLayoutIdLst>
</p:sldMaster>""")
        zf.writestr("ppt/slideMasters/_rels/slideMaster1.xml.rels", """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>
  <Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme1.xml"/>
</Relationships>""")
        zf.writestr("ppt/slideLayouts/slideLayout1.xml", """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank">
  <p:cSld name="Blank"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld>
</p:sldLayout>""")
        zf.writestr("ppt/slideLayouts/_rels/slideLayout1.xml.rels", """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster1.xml"/>
</Relationships>""")
        zf.writestr("ppt/slides/slide1.xml", """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
  <p:cSld><p:spTree>
    <p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>
    <p:sp><p:nvSpPr><p:cNvPr id="2" name="Card A"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="914400" y="914400"/><a:ext cx="3000000" cy="800000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="en-US"/><a:t>Card A</a:t></a:r></a:p></p:txBody></p:sp>
    <p:sp><p:nvSpPr><p:cNvPr id="3" name="Card B"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="4500000" y="914400"/><a:ext cx="3000000" cy="800000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="en-US"/><a:t>Card B</a:t></a:r></a:p></p:txBody></p:sp>
  </p:spTree></p:cSld>
  <p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr>
</p:sld>""")
        zf.writestr("ppt/slides/_rels/slide1.xml.rels", """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>
</Relationships>""")
    return buf.getvalue()


def main() -> None:
    lib_path = Path(sys.argv[1]).resolve()
    lib = ctypes.CDLL(str(lib_path))
    lib.openxml_env_create.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_env_destroy.argtypes = [ctypes.c_void_p]
    lib.openxml_env_budget.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.POINTER(ctypes.c_uint64), ctypes.POINTER(ctypes.c_uint64)]
    lib.openxml_doc_open_zip.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint64, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_doc_release.argtypes = [ctypes.c_void_p]
    lib.openxml_cmd_exec.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.POINTER(EditReceipt), ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_doc_save_zip.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.c_void_p]
    lib.openxml_doc_validate.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(ValReport), ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p]
    lib.openxml_blob_data.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_uint64)]
    lib.openxml_blob_release.argtypes = [ctypes.c_void_p]
    lib.openxml_view_acquire.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_view_release.argtypes = [ctypes.c_void_p]
    lib.openxml_view_exec.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_result_release.argtypes = [ctypes.c_void_p]
    lib.openxml_error_release.argtypes = [ctypes.c_void_p]

    env = ctypes.c_void_p()
    assert lib.openxml_env_create(None, ctypes.byref(env)) == OPENXML_OK
    pptx = _make_pptx()
    doc = ctypes.c_void_p()
    assert lib.openxml_doc_open_zip(env, pptx, len(pptx), None, ctypes.byref(doc)) == OPENXML_OK
    keep: list[object] = []
    rc = EditReceipt()
    err = ctypes.c_void_p()

    # Register poster PNG and embed MP4 video + MP3 audio.
    png = _sample_png()
    img = CmdAddImageResource()
    img.hdr = Hdr(ctypes.sizeof(img), 0, 0)
    img.present_bits = (1 << 0) | (1 << 2) | (1 << 3)
    img.data = _make_bytes(png, keep)
    img.mime_type = _make_str("image/png", keep)
    img.name = _make_str("poster.png", keep)
    assert lib.openxml_cmd_exec(doc, None, OP_PACKAGE_ADD_IMAGE_RESOURCE, ctypes.byref(img), ctypes.byref(rc), ctypes.byref(err)) == OPENXML_OK

    mp4 = b"\x00\x00\x00\x18ftypisom\x00\x00\x02\x00isommp41"
    bnds = Bounds(Hdr(ctypes.sizeof(Bounds), 0, 0), 0xF, 0, 914400, 2200000, 4572000, 2743200)
    vid = CmdAddAvMedia()
    vid.hdr = Hdr(ctypes.sizeof(vid), 0, 0)
    vid.present_bits = (1 << 0) | (1 << 2) | (1 << 3) | (1 << 7) | (1 << 8) | (1 << 9) | (1 << 10) | (1 << 11) | (1 << 13)
    vid.slide_locator = _make_str("0", keep)
    vid.data = _make_bytes(mp4, keep)
    vid.poster_source_resource = _make_str("ppt/media/poster.png", keep)
    vid.extension = _make_str("mp4", keep)
    vid.bounds = ctypes.pointer(bnds)
    vid.volume_pct100k = 80000
    vid.media_kind = MEDIA_VIDEO
    vid.auto_play = OPENXML_TRIBOOL_YES
    vid.loop = OPENXML_TRIBOOL_YES
    vid.full_screen = OPENXML_TRIBOOL_YES
    assert lib.openxml_cmd_exec(doc, None, OP_DECK_ADD_AV_MEDIA, ctypes.byref(vid), ctypes.byref(rc), ctypes.byref(err)) == OPENXML_OK
    video_id = rc.changed
    assert video_id >= 4

    mp3 = b"ID3\x03\x00\x00\x00\x00\x00\x00\xff\xfb\x90\x00\x00\x00"
    aud = CmdAddAvMedia()
    aud.hdr = Hdr(ctypes.sizeof(aud), 0, 0)
    aud.present_bits = (1 << 0) | (1 << 3) | (1 << 9) | (1 << 12)
    aud.slide_locator = _make_str("0", keep)
    aud.data = _make_bytes(mp3, keep)
    aud.extension = _make_str("mp3", keep)
    aud.media_kind = MEDIA_AUDIO
    aud.muted = OPENXML_TRIBOOL_YES
    assert lib.openxml_cmd_exec(doc, None, OP_DECK_ADD_AV_MEDIA, ctypes.byref(aud), ctypes.byref(rc), ctypes.byref(err)) == OPENXML_OK

    # Transition + animations on shapes 2 and 3.
    tr = CmdSetTransition()
    tr.hdr = Hdr(ctypes.sizeof(tr), 0, 0)
    tr.present_bits = 7
    tr.slide_locator = _make_str("0", keep)
    tr.kind = _make_str("wipe", keep)
    tr.speed = _make_str("fast", keep)
    tr.direction = _make_str("left", keep)
    tr.duration_ms = 900
    assert lib.openxml_cmd_exec(doc, None, OP_DECK_SET_TRANSITION, ctypes.byref(tr), ctypes.byref(rc), ctypes.byref(err)) == OPENXML_OK

    for sid, cat, eff in (("2", "entrance", "fade"), ("3", "exit", "fly")):
        a = CmdAddAnimation()
        a.hdr = Hdr(ctypes.sizeof(a), 0, 0)
        a.present_bits = 7
        a.slide_locator = _make_str("0", keep)
        a.shape_locator = _make_str(sid, keep)
        a.category = _make_str(cat, keep)
        a.effect = _make_str(eff, keep)
        a.trigger = _make_str("on_click", keep)
        assert lib.openxml_cmd_exec(doc, None, OP_DECK_ADD_ANIMATION, ctypes.byref(a), ctypes.byref(rc), ctypes.byref(err)) == OPENXML_OK

    # Inspect animations via ReadView.
    view = ctypes.c_void_p()
    assert lib.openxml_view_acquire(doc, ctypes.byref(view)) == OPENXML_OK
    q = CmdInspectAnimations()
    q.hdr = Hdr(ctypes.sizeof(q), 0, 0)
    q.slide_locator = _make_str("0", keep)
    res = ctypes.c_void_p()
    assert lib.openxml_view_exec(view, OP_DECK_INSPECT_ANIMATIONS, ctypes.byref(q), ctypes.byref(res), ctypes.byref(err)) == OPENXML_OK
    lib.openxml_result_release(res)
    lib.openxml_view_release(view)

    # Deleting animated shape 2 must leave zero dangling spid references.
    ds = CmdDeleteShape()
    ds.hdr = Hdr(ctypes.sizeof(ds), 0, 0)
    ds.shape_locator = _make_str("2", keep)
    assert lib.openxml_cmd_exec(doc, None, OP_DECK_DELETE_SHAPE, ctypes.byref(ds), ctypes.byref(rc), ctypes.byref(err)) == OPENXML_OK

    # Nonexistent node_id rejected with OPENXML_ERR_STALE_LOCATOR.
    rm_bad = CmdRemoveAnimation()
    rm_bad.hdr = Hdr(ctypes.sizeof(rm_bad), 0, 0)
    rm_bad.present_bits = (1 << 1)
    rm_bad.slide_locator = _make_str("0", keep)
    rm_bad.node_id = 77777
    r_bad = lib.openxml_cmd_exec(doc, None, OP_DECK_REMOVE_ANIMATION, ctypes.byref(rm_bad), ctypes.byref(rc), ctypes.byref(err))
    if err:
        lib.openxml_error_release(err)
        err = ctypes.c_void_p()
    assert r_bad == OPENXML_ERR_STALE_LOCATOR

    # Validate & save ZIP.
    rep = ValReport()
    assert lib.openxml_doc_validate(doc, None, ctypes.byref(rep), None, 0, None) == OPENXML_OK
    assert (rep.historical, rep.current, rep.introduced) == (0, 0, 0)
    lease = ctypes.c_void_p()
    assert lib.openxml_doc_save_zip(doc, ctypes.byref(lease), None) == OPENXML_OK
    ptr = ctypes.c_void_p()
    sz = ctypes.c_uint64()
    lib.openxml_blob_data(lease, ctypes.byref(ptr), ctypes.byref(sz))
    saved = ctypes.string_at(ptr.value, sz.value)
    lib.openxml_blob_release(lease)
    lib.openxml_doc_release(doc)

    # Independent zipfile/ElementTree audit.
    with zipfile.ZipFile(io.BytesIO(saved), "r") as zf:
        assert zf.testzip() is None
        s1 = ET.fromstring(zf.read("ppt/slides/slide1.xml"))
        rels = ET.fromstring(zf.read("ppt/slides/_rels/slide1.xml.rels"))
        ct = ET.fromstring(zf.read("[Content_Types].xml"))
        assert s1.find(f".//{{{NS_A}}}videoFile") is not None
        assert s1.find(f".//{{{NS_A}}}audioFile") is not None
        assert s1.find(f".//{{{NS_P14}}}media") is not None
        tags = [el.tag for el in s1]
        assert tags.index(f"{{{NS_P}}}transition") < tags.index(f"{{{NS_P}}}timing")
        timing = s1.find(f"{{{NS_P}}}timing")
        assert timing is not None
        spids = {el.attrib.get("spid") for el in timing.findall(f".//{{{NS_P}}}spTgt")}
        assert "2" not in spids and "3" in spids
        rel_types = {el.attrib["Type"] for el in rels}
        assert any(t.endswith("/video") for t in rel_types)
        assert any(t.endswith("/audio") for t in rel_types)
        assert any(t.endswith("/media") for t in rel_types)
        assert any(t.endswith("/image") for t in rel_types)
        exts = {el.attrib.get("Extension") for el in ct.findall(f"{{{NS_CT}}}Default")}
        assert "mp4" in exts and "mp3" in exts
        assert zf.read("ppt/media/media1.mp4") == mp4
        assert zf.read("ppt/media/media1.mp3") == mp3

    # Reopen and revalidate (0, 0, 0).
    reopened = ctypes.c_void_p()
    assert lib.openxml_doc_open_zip(env, saved, len(saved), None, ctypes.byref(reopened)) == OPENXML_OK
    rep2 = ValReport()
    assert lib.openxml_doc_validate(reopened, None, ctypes.byref(rep2), None, 0, None) == OPENXML_OK
    assert (rep2.historical, rep2.current, rep2.introduced) == (0, 0, 0)
    lib.openxml_doc_release(reopened)

    # Zero leaks across all 7 accounts.
    for b in range(7):
        used = ctypes.c_uint64()
        limit = ctypes.c_uint64()
        assert lib.openxml_env_budget(env, b, ctypes.byref(used), ctypes.byref(limit)) == OPENXML_OK
        assert used.value == 0, f"budget {b} leaked {used.value} bytes"
    lib.openxml_env_destroy(env)
    print("conformance_deck_media_animations PASSED")


if __name__ == "__main__":
    main()
