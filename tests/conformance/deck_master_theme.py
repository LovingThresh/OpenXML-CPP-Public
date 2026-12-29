"""End-to-end ctypes conformance test for PresentationML master, layout, and theme writes."""
from __future__ import annotations

import argparse
import ctypes
import io
from pathlib import Path
import sys
import xml.etree.ElementTree as ET
import zipfile


OPENXML_OK = 0
OPENXML_CHANGE_SCOPE_PARTS = 1
OPENXML_CHANGE_KIND_THEME = 3
OPENXML_CHANGE_KIND_MASTER = 4
OPENXML_TRIBOOL_NO = 1
OPENXML_TRIBOOL_YES = 2
OPENXML_VALUE_KIND_OBJECT = 0
OPENXML_VALUE_KIND_ARRAY = 1
OPENXML_VALUE_KIND_TEXT = 2
OPENXML_VALUE_KIND_INTEGER = 3
OPENXML_VALUE_KIND_NUMBER = 4
OPENXML_VALUE_KIND_BOOL = 5
OPENXML_VALUE_KIND_NIL = 6

OP_DECK_ADD_SLIDE = 0x03010001
OP_DECK_LIST_LAYOUTS = 0x03010009
OP_DECK_INSPECT_THEME = 0x0301000A
OP_DECK_SET_THEME_COLORS_FONTS = 0x0301000C
OP_DECK_EDIT_MASTER_LAYOUT = 0x0301000D
OP_DECK_CLONE_LAYOUT = 0x0301000E
OP_DECK_ADD_SHAPE = 0x03030001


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


class Borrow(ctypes.Structure):
    _fields_ = [("root", ctypes.c_uint64), ("revision", ctypes.c_uint64)]


class ChangeSet(ctypes.Structure):
    _fields_ = [
        ("root", ctypes.c_uint64),
        ("base_revision", ctypes.c_uint64),
        ("revision", ctypes.c_uint64),
        ("scope", ctypes.c_uint32),
        ("count", ctypes.c_uint32),
        ("reported", ctypes.c_uint32),
        ("truncated", ctypes.c_uint32),
    ]


class PartChange(ctypes.Structure):
    _fields_ = [
        ("uri", Str),
        ("generation", ctypes.c_uint64),
        ("kind", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]


class Bounds(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("left_emu", ctypes.c_int64),
        ("top_emu", ctypes.c_int64),
        ("width_emu", ctypes.c_int64),
        ("height_emu", ctypes.c_int64),
    ]


class ValueNode(ctypes.Structure):
    _fields_ = [
        ("integer_value", ctypes.c_int64),
        ("number_value", ctypes.c_double),
        ("parent_idx", ctypes.c_uint32),
        ("key_offset", ctypes.c_uint32),
        ("key_len", ctypes.c_uint32),
        ("text_offset", ctypes.c_uint32),
        ("text_len", ctypes.c_uint32),
        ("kind", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
        ("flags", ctypes.c_uint16),
    ]


class ValueTree(ctypes.Structure):
    _fields_ = [("hdr", Hdr), ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64), ("nodes", Slice), ("utf8_pool", Str)]


class ResultView(ctypes.Structure):
    _fields_ = [("hdr", Hdr), ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64), ("revision", ctypes.c_uint64), ("nodes", Slice), ("utf8_pool", Str)]


class CmdSetTheme(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("master_locator", Str),
        ("theme_locator", Str),
        ("theme_name", Str),
        ("colors", ctypes.POINTER(ValueTree)),
        ("major_latin_font", Str),
        ("major_east_asia_font", Str),
        ("major_complex_script_font", Str),
        ("minor_latin_font", Str),
        ("minor_east_asia_font", Str),
        ("minor_complex_script_font", Str),
    ]


class CmdEditMasterLayout(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("master_locator", Str),
        ("layout_locator", Str),
        ("name", Str),
        ("background_kind", Str),
        ("background_start", Str),
        ("background_end", Str),
        ("background_angle_deg", ctypes.c_double),
        ("text_styles", ctypes.POINTER(ValueTree)),
        ("background_color_rgba8", ctypes.c_uint32),
        ("background_alpha_pct100k", ctypes.c_int32),
        ("show_master_shapes", ctypes.c_uint8),
        ("preserve", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]


class CmdCloneLayout(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("source_layout_locator", Str),
        ("name", Str),
        ("target_master_locator", Str),
        ("type_attr", Str),
        ("preserve", ctypes.c_uint8),
        ("show_master_shapes", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]


class CmdAddSlide(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("layout", Str),
        ("position", ctypes.POINTER(ValueTree)),
        ("after", ctypes.POINTER(ValueTree)),
    ]


class CmdListLayouts(ctypes.Structure):
    _fields_ = [("hdr", Hdr), ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64)]


class CmdAddShape(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64), ("present_bits_hi2", ctypes.c_uint64),
        ("slide_locator", Str),
        ("preset", Str),
        ("bounds", ctypes.POINTER(Bounds)),
        ("name", Str),
        ("fill", ctypes.POINTER(ValueTree)),
        ("line", ctypes.POINTER(ValueTree)),
        ("text", Str),
        ("paragraphs", ctypes.POINTER(ValueTree)),
        ("runs", ctypes.POINTER(ValueTree)),
        ("font", Str),
        ("east_asia_font", Str),
        ("complex_script_font", Str),
        ("underline", Str),
        ("alignment", Str),
        ("vertical_alignment", Str),
        ("word_wrap", Str),
        ("auto_fit", Str),
        ("insets", ctypes.POINTER(ValueTree)),
        ("bullet", ctypes.POINTER(ValueTree)),
        ("shadow", ctypes.POINTER(ValueTree)),
        ("text_body", ctypes.POINTER(ValueTree)),
        ("body_pr", ctypes.POINTER(ValueTree)),
        ("style", ctypes.POINTER(ValueTree)),
        ("corner_radius", ctypes.c_double),
        ("corner_radius_emu", ctypes.c_int64),
        ("adjustments", ctypes.POINTER(ValueTree)),
        ("corner_radius_pt100", ctypes.c_int32),
        ("size_pt100", ctypes.c_int32),
        ("color_rgba8", ctypes.c_uint32),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("strike", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 1),
    ]


def make_str(s: str, keep: list[object]) -> Str:
    buf = ctypes.create_string_buffer(s.encode("utf-8"))
    keep.append(buf)
    return Str(ctypes.addressof(buf), len(buf.raw) - 1, 0)


def build_value_tree(obj: object, keep: list[object]) -> ValueTree:
    nodes: list[ValueNode] = []
    pool = bytearray()

    def intern(text: str) -> tuple[int, int]:
        raw = text.encode("utf-8")
        off = len(pool)
        pool.extend(raw)
        return off, len(raw)

    def emit(val: object, parent: int, key: str | None) -> None:
        n = ValueNode()
        n.parent_idx = parent
        if key is not None:
            n.key_offset, n.key_len = intern(key)
        idx = len(nodes)
        nodes.append(n)
        if val is None:
            n.kind = OPENXML_VALUE_KIND_NIL
        elif isinstance(val, bool):
            n.kind = OPENXML_VALUE_KIND_BOOL
            n.integer_value = 1 if val else 0
        elif isinstance(val, int):
            n.kind = OPENXML_VALUE_KIND_INTEGER
            n.integer_value = val
        elif isinstance(val, str):
            n.kind = OPENXML_VALUE_KIND_TEXT
            n.text_offset, n.text_len = intern(val)
        elif isinstance(val, dict):
            n.kind = OPENXML_VALUE_KIND_OBJECT
            for k, v in val.items():
                emit(v, idx, k)
        elif isinstance(val, list):
            n.kind = OPENXML_VALUE_KIND_ARRAY
            for v in val:
                emit(v, idx, None)
        else:
            raise TypeError(f"unsupported value: {val!r}")

    emit(obj, 0xFFFFFFFF, None)
    arr = (ValueNode * len(nodes))(*nodes)
    pool_buf = ctypes.create_string_buffer(bytes(pool), len(pool))
    keep.extend([arr, pool_buf])
    tree = ValueTree()
    tree.hdr.struct_size = ctypes.sizeof(ValueTree)
    tree.nodes = Slice(ctypes.addressof(arr), len(nodes), ctypes.sizeof(ValueNode))
    tree.utf8_pool = Str(ctypes.addressof(pool_buf) if pool else None, len(pool), 0)
    return tree


def _theme_xml(name: str, accent1: str, major: str, minor: str) -> str:
    return (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<a:theme xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" name="{name}">'
        '<a:themeElements><a:clrScheme name="Custom">'
        '<a:dk1><a:sysClr val="windowText" lastClr="000000"/></a:dk1>'
        '<a:lt1><a:sysClr val="window" lastClr="FFFFFF"/></a:lt1>'
        '<a:dk2><a:srgbClr val="44546A"/></a:dk2>'
        '<a:lt2><a:srgbClr val="E7E6E6"/></a:lt2>'
        f'<a:accent1><a:srgbClr val="{accent1}"/></a:accent1>'
        '<a:accent2><a:srgbClr val="ED7D31"/></a:accent2>'
        '<a:accent3><a:srgbClr val="A5A5A5"/></a:accent3>'
        '<a:accent4><a:srgbClr val="FFC000"/></a:accent4>'
        '<a:accent5><a:srgbClr val="5B9BD5"/></a:accent5>'
        '<a:accent6><a:srgbClr val="70AD47"/></a:accent6>'
        '<a:hlink><a:srgbClr val="0563C1"/></a:hlink>'
        '<a:folHlink><a:srgbClr val="954F72"/></a:folHlink>'
        '</a:clrScheme>'
        f'<a:fontScheme name="Fonts"><a:majorFont><a:latin typeface="{major}"/><a:ea typeface="Microsoft YaHei"/><a:cs typeface=""/></a:majorFont>'
        f'<a:minorFont><a:latin typeface="{minor}"/><a:ea typeface="Microsoft YaHei"/><a:cs typeface=""/></a:minorFont></a:fontScheme>'
        '<a:fmtScheme name="Office">'
        '<a:fillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:fillStyleLst>'
        '<a:lnStyleLst><a:ln w="6350"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln><a:ln w="12700"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln><a:ln w="19050"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln></a:lnStyleLst>'
        '<a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst>'
        '<a:bgFillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:bgFillStyleLst>'
        '</a:fmtScheme></a:themeElements></a:theme>'
    )


def _master_xml(name: str, bg_hex: str, layout_id: int) -> str:
    return (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<p:sldMaster xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
        'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
        'xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">'
        f'<p:cSld name="{name}"><p:bg><p:bgPr><a:solidFill><a:srgbClr val="{bg_hex}"/></a:solidFill><a:effectLst/></p:bgPr></p:bg>'
        '<p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld>'
        '<p:clrMap bg1="lt1" tx1="dk1" bg2="lt2" tx2="dk2" accent1="accent1" accent2="accent2" '
        'accent3="accent3" accent4="accent4" accent5="accent5" accent6="accent6" hlink="hlink" folHlink="folHlink"/>'
        f'<p:sldLayoutIdLst><p:sldLayoutId id="{layout_id}" r:id="rId1"/></p:sldLayoutIdLst>'
        '<p:txStyles>'
        '<p:titleStyle><a:lvl1pPr><a:defRPr sz="3200" b="1"><a:solidFill><a:srgbClr val="112233"/></a:solidFill><a:latin typeface="Calibri"/></a:defRPr></a:lvl1pPr></p:titleStyle>'
        '<p:bodyStyle><a:lvl1pPr><a:defRPr sz="1800"><a:solidFill><a:srgbClr val="334455"/></a:solidFill><a:latin typeface="Arial"/></a:defRPr></a:lvl1pPr></p:bodyStyle>'
        '</p:txStyles></p:sldMaster>'
    )


def build_base_pptx() -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("[Content_Types].xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Default Extension="xml" ContentType="application/xml"/>'
            '<Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>'
            '<Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/>'
            '<Override PartName="/ppt/slideMasters/slideMaster2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/>'
            '<Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>'
            '<Override PartName="/ppt/slideLayouts/slideLayout2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>'
            '<Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>'
            '<Override PartName="/ppt/theme/theme2.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>'
            '<Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>'
            '<Override PartName="/ppt/slides/slide2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>'
            '<Override PartName="/ppt/slides/slide3.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>'
            '</Types>')
        zf.writestr("_rels/.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/>'
            '</Relationships>')
        zf.writestr("ppt/presentation.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
            'xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">'
            '<p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/><p:sldMasterId id="2147483649" r:id="rId2"/></p:sldMasterIdLst>'
            '<p:sldIdLst><p:sldId id="256" r:id="rId3"/><p:sldId id="257" r:id="rId4"/><p:sldId id="258" r:id="rId5"/></p:sldIdLst>'
            '<p:sldSz cx="12192000" cy="6858000"/><p:notesSz cx="6858000" cy="9144000"/></p:presentation>')
        zf.writestr("ppt/_rels/presentation.xml.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/>'
            '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster2.xml"/>'
            '<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/>'
            '<Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide2.xml"/>'
            '<Relationship Id="rId5" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide3.xml"/>'
            '</Relationships>')
        zf.writestr("ppt/theme/theme1.xml", _theme_xml("CorpBlue", "2B579A", "Calibri", "Arial"))
        zf.writestr("ppt/theme/theme2.xml", _theme_xml("ForestGreen", "107C10", "Georgia", "Verdana"))
        zf.writestr("ppt/slideMasters/slideMaster1.xml", _master_xml("MasterOne", "F0F4F8", 2147483650))
        zf.writestr("ppt/slideMasters/_rels/slideMaster1.xml.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>'
            '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme1.xml"/>'
            '</Relationships>')
        zf.writestr("ppt/slideMasters/slideMaster2.xml", _master_xml("MasterTwo", "FFF8E7", 2147483651))
        zf.writestr("ppt/slideMasters/_rels/slideMaster2.xml.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout2.xml"/>'
            '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme2.xml"/>'
            '</Relationships>')
        zf.writestr("ppt/slideLayouts/slideLayout1.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
            'xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="title">'
            '<p:cSld name="LayoutOne"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sldLayout>')
        zf.writestr("ppt/slideLayouts/_rels/slideLayout1.xml.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster1.xml"/>'
            '</Relationships>')
        zf.writestr("ppt/slideLayouts/slideLayout2.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
            'xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank">'
            '<p:cSld name="LayoutTwo"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sldLayout>')
        zf.writestr("ppt/slideLayouts/_rels/slideLayout2.xml.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster2.xml"/>'
            '</Relationships>')
        for i, (sname, layout_file) in enumerate((("Overview", "slideLayout1.xml"), ("Metrics", "slideLayout1.xml"), ("Isolated", "slideLayout2.xml")), start=1):
            zf.writestr(f"ppt/slides/slide{i}.xml",
                '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                '<p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
                'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
                'xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">'
                f'<p:cSld name="{sname}"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sld>')
            zf.writestr(f"ppt/slides/_rels/slide{i}.xml.rels",
                '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
                f'<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/{layout_file}"/>'
                '</Relationships>')
    return buf.getvalue()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("library")
    parser.add_argument("--sample-out", default="")
    args = parser.parse_args()

    lib = ctypes.CDLL(args.library)
    lib.openxml_env_create.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_env_destroy.argtypes = [ctypes.c_void_p]
    lib.openxml_env_budget.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.POINTER(ctypes.c_uint64), ctypes.POINTER(ctypes.c_uint64)]
    lib.openxml_doc_open_zip.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint64, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_doc_save_zip.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.c_void_p]
    lib.openxml_doc_validate.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(ValReport), ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p]
    lib.openxml_doc_release.argtypes = [ctypes.c_void_p]
    lib.openxml_view_acquire.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_view_borrow.argtypes = [ctypes.c_void_p, ctypes.POINTER(Borrow)]
    lib.openxml_view_changes.argtypes = [ctypes.c_void_p, ctypes.POINTER(Borrow), ctypes.POINTER(ChangeSet), ctypes.POINTER(PartChange), ctypes.c_uint32]
    lib.openxml_view_exec.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_view_release.argtypes = [ctypes.c_void_p]
    lib.openxml_result_as_value.argtypes = [ctypes.c_void_p]
    lib.openxml_result_as_value.restype = ctypes.POINTER(ResultView)
    lib.openxml_result_release.argtypes = [ctypes.c_void_p]
    lib.openxml_cmd_exec.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_blob_data.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_uint64)]
    lib.openxml_blob_release.argtypes = [ctypes.c_void_p]

    env = ctypes.c_void_p()
    assert lib.openxml_env_create(None, ctypes.byref(env)) == OPENXML_OK
    src = build_base_pptx()
    src_buf = ctypes.create_string_buffer(src, len(src))
    doc = ctypes.c_void_p()
    assert lib.openxml_doc_open_zip(env, src_buf, len(src), None, ctypes.byref(doc)) == OPENXML_OK

    def acquire_view() -> tuple[ctypes.c_void_p, Borrow]:
        v = ctypes.c_void_p()
        assert lib.openxml_view_acquire(doc, ctypes.byref(v)) == OPENXML_OK
        b = Borrow()
        assert lib.openxml_view_borrow(v, ctypes.byref(b)) == OPENXML_OK
        return v, b

    def check_changes(new_v: ctypes.c_void_p, old_b: Borrow) -> dict[str, int]:
        cs = ChangeSet()
        parts = (PartChange * 32)()
        assert lib.openxml_view_changes(new_v, ctypes.byref(old_b), ctypes.byref(cs), parts, 32) == OPENXML_OK
        assert cs.scope == OPENXML_CHANGE_SCOPE_PARTS, f"expected PARTS scope, got {cs.scope}"
        out: dict[str, int] = {}
        for i in range(cs.reported):
            uri = ctypes.string_at(parts[i].uri.ptr, parts[i].uri.byte_len).decode("utf-8")
            out[uri] = parts[i].kind
        return out

    def add_shape(slide: str, preset: str, x: int, y: int, w: int, h: int, name: str,
                  fill_hex: str, text: str, text_rgba: int, size_pt100: int, bold: bool = False) -> None:
        keep: list[object] = []
        b = Bounds()
        b.hdr.struct_size = ctypes.sizeof(Bounds)
        b.present_bits = 0x0F
        b.left_emu, b.top_emu, b.width_emu, b.height_emu = x, y, w, h
        ft = build_value_tree({"kind": "solid", "color": fill_hex}, keep)
        req = CmdAddShape()
        req.hdr.struct_size = ctypes.sizeof(CmdAddShape)
        req.present_bits = (1 << 0) | (1 << 1) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 8) | (1 << 12) | (1 << 13) | (1 << 22) | (1 << 23) | (1 << 24)
        req.slide_locator = make_str(slide, keep)
        req.preset = make_str(preset, keep)
        req.bounds = ctypes.pointer(b)
        req.name = make_str(name, keep)
        req.fill = ctypes.pointer(ft)
        req.text = make_str(text, keep)
        req.font = make_str("Segoe UI", keep)
        req.alignment = make_str("left", keep)
        req.vertical_alignment = make_str("middle", keep)
        req.size_pt100 = size_pt100
        req.color_rgba8 = text_rgba
        req.bold = OPENXML_TRIBOOL_YES if bold else OPENXML_TRIBOOL_NO
        rcpt = EditReceipt()
        assert lib.openxml_cmd_exec(doc, None, OP_DECK_ADD_SHAPE, ctypes.byref(req), ctypes.byref(rcpt), None) == OPENXML_OK

    v1, b1 = acquire_view()

    # 1. Update theme1 palette + fonts.
    keep: list[object] = []
    colors = build_value_tree({
        "dk1": "#101820", "lt1": "#F7F9FC",
        "accent1": "#1B6E8C", "accent2": "#D95F02",
    }, keep)
    treq = CmdSetTheme()
    treq.hdr.struct_size = ctypes.sizeof(CmdSetTheme)
    treq.present_bits = (1 << 0) | (1 << 2) | (1 << 3) | (1 << 4) | (1 << 7)
    treq.master_locator = make_str("master:0", keep)
    treq.theme_name = make_str("OceanSlate", keep)
    treq.colors = ctypes.pointer(colors)
    treq.major_latin_font = make_str("Segoe UI", keep)
    treq.minor_latin_font = make_str("Calibri", keep)
    rcpt = EditReceipt()
    assert lib.openxml_cmd_exec(doc, None, OP_DECK_SET_THEME_COLORS_FONTS, ctypes.byref(treq), ctypes.byref(rcpt), None) == OPENXML_OK

    v2, b2 = acquire_view()
    chg12 = check_changes(v2, b1)
    assert chg12.get("ppt/slides/slide1.xml") == OPENXML_CHANGE_KIND_THEME
    assert chg12.get("ppt/slides/slide2.xml") == OPENXML_CHANGE_KIND_THEME
    assert "ppt/slides/slide3.xml" not in chg12

    # 2. Edit master:0 (background + text styles).
    keep2: list[object] = []
    styles = build_value_tree({
        "title": {"size_pt": 34, "bold": True, "color": "#101820", "font": "Segoe UI"},
        "body": {"size_pt": 16, "color": "#2C3E50"},
    }, keep2)
    mreq = CmdEditMasterLayout()
    mreq.hdr.struct_size = ctypes.sizeof(CmdEditMasterLayout)
    mreq.present_bits = (1 << 0) | (1 << 2) | (1 << 3) | (1 << 7) | (1 << 10) | (1 << 11)
    mreq.master_locator = make_str("master:0", keep2)
    mreq.name = make_str("Corporate Master", keep2)
    mreq.background_kind = make_str("solid", keep2)
    mreq.background_color_rgba8 = 0xEBF2F7FF
    mreq.preserve = OPENXML_TRIBOOL_YES
    mreq.text_styles = ctypes.pointer(styles)
    assert lib.openxml_cmd_exec(doc, None, OP_DECK_EDIT_MASTER_LAYOUT, ctypes.byref(mreq), ctypes.byref(rcpt), None) == OPENXML_OK

    v3, b3 = acquire_view()
    chg23 = check_changes(v3, b2)
    assert chg23.get("ppt/slides/slide1.xml") == OPENXML_CHANGE_KIND_MASTER
    assert chg23.get("ppt/slides/slide2.xml") == OPENXML_CHANGE_KIND_MASTER
    assert "ppt/slides/slide3.xml" not in chg23

    # 3. Edit layout:0 with gradient background.
    keep3: list[object] = []
    lreq = CmdEditMasterLayout()
    lreq.hdr.struct_size = ctypes.sizeof(CmdEditMasterLayout)
    lreq.present_bits = (1 << 1) | (1 << 2) | (1 << 3) | (1 << 4) | (1 << 5) | (1 << 6) | (1 << 9)
    lreq.layout_locator = make_str("layout:0", keep3)
    lreq.name = make_str("Hero Gradient", keep3)
    lreq.background_kind = make_str("gradient", keep3)
    lreq.background_start = make_str("1B6E8C", keep3)
    lreq.background_end = make_str("0F2940", keep3)
    lreq.background_angle_deg = 135.0
    lreq.show_master_shapes = OPENXML_TRIBOOL_NO
    assert lib.openxml_cmd_exec(doc, None, OP_DECK_EDIT_MASTER_LAYOUT, ctypes.byref(lreq), ctypes.byref(rcpt), None) == OPENXML_OK

    v4, b4 = acquire_view()
    chg34 = check_changes(v4, b3)
    assert "ppt/slideLayouts/slideLayout1.xml" in chg34
    assert "ppt/slides/slide3.xml" not in chg34

    # 4. Clone layout:0 as Executive Two-Column (twoObj).
    keep4: list[object] = []
    creq = CmdCloneLayout()
    creq.hdr.struct_size = ctypes.sizeof(CmdCloneLayout)
    creq.present_bits = (1 << 1) | (1 << 2) | (1 << 3)
    creq.source_layout_locator = make_str("layout:0", keep4)
    creq.name = make_str("Executive Two-Column", keep4)
    creq.type_attr = make_str("twoObj", keep4)
    creq.preserve = OPENXML_TRIBOOL_YES
    creq.show_master_shapes = OPENXML_TRIBOOL_YES
    assert lib.openxml_cmd_exec(doc, None, OP_DECK_CLONE_LAYOUT, ctypes.byref(creq), ctypes.byref(rcpt), None) == OPENXML_OK

    v5, _ = acquire_view()
    chg45 = check_changes(v5, b4)
    assert "ppt/slideLayouts/slideLayout3.xml" in chg45
    assert "ppt/slideMasters/slideMaster1.xml" in chg45
    assert "ppt/slides/slide3.xml" not in chg45

    # Verify list_layouts reports the cloned layout.
    list_req = CmdListLayouts()
    list_req.hdr.struct_size = ctypes.sizeof(CmdListLayouts)
    lres = ctypes.c_void_p()
    assert lib.openxml_view_exec(v5, OP_DECK_LIST_LAYOUTS, ctypes.byref(list_req), ctypes.byref(lres), None) == OPENXML_OK
    lv = lib.openxml_result_as_value(lres).contents
    pool_text = ctypes.string_at(lv.utf8_pool.ptr, lv.utf8_pool.byte_len).decode("utf-8")
    assert "Executive Two-Column" in pool_text and "TwoContent" in pool_text
    lib.openxml_result_release(lres)

    # Add slide 4 bound to the cloned layout.
    keep5: list[object] = []
    areq = CmdAddSlide()
    areq.hdr.struct_size = ctypes.sizeof(CmdAddSlide)
    areq.present_bits = 1
    areq.layout = make_str("Executive Two-Column", keep5)
    assert lib.openxml_cmd_exec(doc, None, OP_DECK_ADD_SLIDE, ctypes.byref(areq), ctypes.byref(rcpt), None) == OPENXML_OK

    # Populate crisp visual content on all 4 slides for rendering inspection.
    add_shape("slide:0", "rect", 900000, 1400000, 140000, 3200000, "AccentBar", "#D95F02", "", 0xFFFFFFFF, 1200)
    add_shape("slide:0", "roundRect", 1250000, 1500000, 9600000, 1700000, "HeroTitle", "#0F2940",
              "Theme: OceanSlate  |  Master 1 Gradient Layout", 0xFFFFFFFF, 3000, True)
    add_shape("slide:0", "roundRect", 1250000, 3450000, 9600000, 1100000, "HeroSub", "#1B6E8C",
              "Updated palette (#1B6E8C / #D95F02), fonts (Segoe UI / Calibri), and layout inheritance", 0xF7F9FCFF, 1800, False)

    add_shape("slide:1", "roundRect", 800000, 700000, 10592000, 950000, "S2Header", "#0F2940",
              "Slide 2: Inherits Updated Master 1 & Layout 1", 0xFFFFFFFF, 2600, True)
    add_shape("slide:1", "roundRect", 800000, 2100000, 3200000, 3200000, "Kpi1", "#1B6E8C",
              "accent1\n#1B6E8C\nTheme Updated", 0xFFFFFFFF, 2200, True)
    add_shape("slide:1", "roundRect", 4496000, 2100000, 3200000, 3200000, "Kpi2", "#D95F02",
              "accent2\n#D95F02\nTheme Updated", 0xFFFFFFFF, 2200, True)
    add_shape("slide:1", "roundRect", 8192000, 2100000, 3200000, 3200000, "Kpi3", "#EBF2F7",
              "Master 1 BG\n#EBF2F7\nPARTS Closure", 0x101820FF, 2200, True)

    add_shape("slide:2", "roundRect", 800000, 900000, 10592000, 1100000, "S3Header", "#107C10",
              "Slide 3: Master 2 (ForestGreen) — Completely Untouched", 0xFFFFFFFF, 2600, True)
    add_shape("slide:2", "roundRect", 800000, 2400000, 10592000, 2600000, "S3Body", "#EBF7EC",
              "Zero invalidation in ChangeSet across theme1, master1, layout1, and clone_layout edits.\nOriginal background #FFF8E7 and font Georgia preserved verbatim.", 0x103810FF, 2000, False)

    add_shape("slide:3", "roundRect", 800000, 700000, 10592000, 950000, "S4Header", "#0F2940",
              "Slide 4: Bound to Cloned Layout 'Executive Two-Column'", 0xFFFFFFFF, 2600, True)
    add_shape("slide:3", "roundRect", 800000, 2050000, 5050000, 3600000, "LeftCol", "#F7F9FC",
              "Left Column\n\n• Cloned from Layout 1\n• Unique layout_id >= 2147483648\n• Type: twoObj (TwoContent)", 0x101820FF, 1900, False)
    add_shape("slide:3", "roundRect", 6342000, 2050000, 5050000, 3600000, "RightCol", "#F7F9FC",
              "Right Column\n\n• Master rel & .rels registered\n• Content_Types Override added\n• Reopen validate: 0/0/0", 0x101820FF, 1900, False)

    # Save ZIP and verify independently.
    lease = ctypes.c_void_p()
    assert lib.openxml_doc_save_zip(doc, ctypes.byref(lease), None) == OPENXML_OK
    ptr = ctypes.c_void_p()
    size = ctypes.c_uint64()
    assert lib.openxml_blob_data(lease, ctypes.byref(ptr), ctypes.byref(size)) == OPENXML_OK
    saved = ctypes.string_at(ptr.value, size.value)
    lib.openxml_blob_release(lease)

    if args.sample_out:
        out_path = Path(args.sample_out)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_bytes(saved)

    with zipfile.ZipFile(io.BytesIO(saved), "r") as zf:
        assert zf.testzip() is None
        names = set(zf.namelist())
        assert "ppt/slideLayouts/slideLayout3.xml" in names
        assert "ppt/slideLayouts/_rels/slideLayout3.xml.rels" in names
        ct_xml = zf.read("[Content_Types].xml").decode("utf-8")
        assert "/ppt/slideLayouts/slideLayout3.xml" in ct_xml
        t1 = ET.fromstring(zf.read("ppt/theme/theme1.xml"))
        assert t1.attrib.get("name") == "OceanSlate"
        ns = {"a": "http://schemas.openxmlformats.org/drawingml/2006/main",
              "p": "http://schemas.openxmlformats.org/presentationml/2006/main"}
        assert t1.find(".//a:clrScheme/a:accent1/a:srgbClr", ns).attrib["val"] == "1B6E8C"
        assert t1.find(".//a:fontScheme/a:majorFont/a:latin", ns).attrib["typeface"] == "Segoe UI"
        t2 = ET.fromstring(zf.read("ppt/theme/theme2.xml"))
        assert t2.attrib.get("name") == "ForestGreen"
        m1 = ET.fromstring(zf.read("ppt/slideMasters/slideMaster1.xml"))
        assert m1.find("p:cSld", ns).attrib["name"] == "Corporate Master"
        assert len(m1.findall("p:sldLayoutIdLst/p:sldLayoutId", ns)) == 2
        l3 = ET.fromstring(zf.read("ppt/slideLayouts/slideLayout3.xml"))
        assert l3.attrib.get("type") == "twoObj"
        assert l3.find("p:cSld", ns).attrib["name"] == "Executive Two-Column"
        s4_rels = zf.read("ppt/slides/_rels/slide4.xml.rels").decode("utf-8")
        assert "slideLayout3.xml" in s4_rels

    # Reopen and validate 0/0/0.
    sbuf = ctypes.create_string_buffer(saved, len(saved))
    reopened = ctypes.c_void_p()
    assert lib.openxml_doc_open_zip(env, sbuf, len(saved), None, ctypes.byref(reopened)) == OPENXML_OK
    report = ValReport()
    assert lib.openxml_doc_validate(reopened, None, ctypes.byref(report), None, 0, None) == OPENXML_OK
    assert report.historical == 0 and report.current == 0 and report.introduced == 0
    lib.openxml_doc_release(reopened)

    for vv in (v5, v4, v3, v2, v1):
        lib.openxml_view_release(vv)
    lib.openxml_doc_release(doc)

    for acct in range(7):
        used = ctypes.c_uint64()
        limit = ctypes.c_uint64()
        assert lib.openxml_env_budget(env, acct, ctypes.byref(used), ctypes.byref(limit)) == OPENXML_OK
        assert used.value == 0, f"budget account {acct} leaked {used.value} bytes"
    assert lib.openxml_env_destroy(env) == OPENXML_OK
    print("deck_master_theme conformance OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
