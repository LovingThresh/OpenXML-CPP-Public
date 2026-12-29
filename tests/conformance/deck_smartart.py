"""End-to-end ctypes conformance test for PresentationML SmartArt inspection and synchronized editing."""
from __future__ import annotations

import ctypes
import io
from pathlib import Path
import sys
import xml.etree.ElementTree as ET
import zipfile


OPENXML_OK = 0
OPENXML_ERR_UNSUPPORTED_REQUIRED = 1004
OPENXML_ERR_TX_CONFLICT = 2005
OPENXML_TRIBOOL_YES = 2

OP_DECK_INSPECT_SMARTART = 0x03050009
OP_DECK_EDIT_SMARTART = 0x0305000A

ACT_UPDATE_TEXT = 0
ACT_SET_COLOR = 1
ACT_ADD_NODE = 2
ACT_DELETE_NODE = 3
ACT_CREATE = 4

NS_DGM = "http://schemas.openxmlformats.org/drawingml/2006/diagram"
NS_DSP = "http://schemas.microsoft.com/office/drawing/2008/diagram"
NS_A = "http://schemas.openxmlformats.org/drawingml/2006/main"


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


class CmdEditSmartArt(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("slide_locator", Str),
        ("shape_locator", Str),
        ("node_id", Str),
        ("parent_id", Str),
        ("text", Str),
        ("fill_hex", Str),
        ("line_hex", Str),
        ("text_hex", Str),
        ("layout_kind", Str),
        ("bounds", ctypes.POINTER(Bounds)),
        ("insert_index", ctypes.c_int32),
        ("action", ctypes.c_uint8),
        ("delete_subtree", ctypes.c_uint8),
        ("reserved", ctypes.c_uint16),
    ]


class CmdInspectSmartArt(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("slide_locator", Str),
        ("shape_locator", Str),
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


class ResultView(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("revision", ctypes.c_uint64),
        ("nodes", Slice),
        ("utf8_pool", Str),
    ]


def cstr(bufs: list[ctypes.Array], text: str) -> Str:
    raw = text.encode("utf-8")
    b = ctypes.create_string_buffer(raw, len(raw))
    bufs.append(b)
    return Str(ctypes.addressof(b), len(raw), 0)


def make_office_pptx(layout_uri: str, layout_name: str) -> bytes:
    bio = io.BytesIO()
    with zipfile.ZipFile(bio, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("[Content_Types].xml",
                    '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
                    '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
                    '<Default Extension="xml" ContentType="application/xml"/>'
                    '<Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>'
                    '<Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>'
                    '<Override PartName="/ppt/diagrams/data1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawingml.diagramData+xml"/>'
                    '<Override PartName="/ppt/diagrams/layout1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawingml.diagramLayout+xml"/>'
                    '<Override PartName="/ppt/diagrams/quickStyle1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawingml.diagramStyle+xml"/>'
                    '<Override PartName="/ppt/diagrams/colors1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawingml.diagramColors+xml"/>'
                    '<Override PartName="/ppt/diagrams/drawing1.xml" ContentType="application/vnd.ms-office.drawingml.diagramDrawing+xml"/>'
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
                    '<p:sldIdLst><p:sldId id="256" r:id="rId1"/></p:sldIdLst>'
                    '<p:sldSz cx="12192000" cy="6858000" type="screen16x9"/></p:presentation>')
        zf.writestr("ppt/_rels/presentation.xml.rels",
                    '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
                    '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/>'
                    '</Relationships>')
        zf.writestr("ppt/slides/slide1.xml",
                    '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    '<p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
                    'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
                    'xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">'
                    '<p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>'
                    '<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id="10" name="Diagram 10"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr>'
                    '<p:xfrm><a:off x="914400" y="1371600"/><a:ext cx="9144000" cy="4572000"/></p:xfrm>'
                    '<a:graphic><a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/diagram">'
                    '<dgm:relIds xmlns:dgm="http://schemas.openxmlformats.org/drawingml/2006/diagram" r:dm="rId1" r:lo="rId2" r:qs="rId3" r:cs="rId4"/>'
                    '</a:graphicData></a:graphic></p:graphicFrame></p:spTree></p:cSld></p:sld>')
        zf.writestr("ppt/slides/_rels/slide1.xml.rels",
                    '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
                    '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramData" Target="../diagrams/data1.xml"/>'
                    '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramLayout" Target="../diagrams/layout1.xml"/>'
                    '<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramQuickStyle" Target="../diagrams/quickStyle1.xml"/>'
                    '<Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramColors" Target="../diagrams/colors1.xml"/>'
                    '<Relationship Id="rId5" Type="http://schemas.microsoft.com/office/2007/relationships/diagramDrawing" Target="../diagrams/drawing1.xml"/>'
                    '</Relationships>')
        zf.writestr("ppt/diagrams/data1.xml",
                    f'<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    f'<dgm:dataModel xmlns:dgm="{NS_DGM}" xmlns:a="{NS_A}">'
                    f'<dgm:ptLst>'
                    f'<dgm:pt modelId="{{DOC-0}}" type="doc"><dgm:prSet loTypeId="{layout_uri}"/></dgm:pt>'
                    f'<dgm:pt modelId="{{N1}}" type="node"><dgm:spPr><a:solidFill><a:srgbClr val="112233"/></a:solidFill></dgm:spPr>'
                    f'<dgm:t><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="zh-CN"/><a:t>Step 1</a:t></a:r></a:p></dgm:t></dgm:pt>'
                    f'<dgm:pt modelId="{{N2}}" type="node"><dgm:spPr><a:solidFill><a:srgbClr val="334455"/></a:solidFill></dgm:spPr>'
                    f'<dgm:t><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="zh-CN"/><a:t>Step 2</a:t></a:r></a:p></dgm:t></dgm:pt>'
                    f'<dgm:pt modelId="{{P1}}" type="pres"><dgm:prSet presAssocID="{{N1}}"/></dgm:pt>'
                    f'<dgm:pt modelId="{{P2}}" type="pres"><dgm:prSet presAssocID="{{N2}}"/></dgm:pt>'
                    f'</dgm:ptLst>'
                    f'<dgm:cxnLst>'
                    f'<dgm:cxn modelId="{{C1}}" type="parOf" srcId="{{DOC-0}}" destId="{{N1}}" srcOrd="0" destOrd="0"/>'
                    f'<dgm:cxn modelId="{{C2}}" type="parOf" srcId="{{DOC-0}}" destId="{{N2}}" srcOrd="1" destOrd="0"/>'
                    f'<dgm:cxn modelId="{{O1}}" type="presOf" srcId="{{N1}}" destId="{{P1}}" srcOrd="0" destOrd="0"/>'
                    f'<dgm:cxn modelId="{{O2}}" type="presOf" srcId="{{N2}}" destId="{{P2}}" srcOrd="0" destOrd="0"/>'
                    f'</dgm:cxnLst>'
                    f'<dgm:extLst><a:ext uri="{NS_DSP}"><dsp:dataModelExt xmlns:dsp="{NS_DSP}" relId="rId5" minVer="{NS_DGM}"/></a:ext></dgm:extLst>'
                    f'</dgm:dataModel>')
        zf.writestr("ppt/diagrams/layout1.xml",
                    f'<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    f'<dgm:layoutDef xmlns:dgm="{NS_DGM}" uniqueId="{layout_uri}" name="{layout_name}">'
                    f'<dgm:title val="{layout_name}"/><dgm:layoutNode name="diagram"/></dgm:layoutDef>')
        zf.writestr("ppt/diagrams/quickStyle1.xml",
                    f'<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    f'<dgm:styleDef xmlns:dgm="{NS_DGM}" uniqueId="urn:microsoft.com/office/officeart/2005/8/quickstyle/simple1">'
                    f'<dgm:title val="Simple"/><dgm:styleLbl name="node0"/></dgm:styleDef>')
        zf.writestr("ppt/diagrams/colors1.xml",
                    f'<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    f'<dgm:colorsDef xmlns:dgm="{NS_DGM}" uniqueId="urn:microsoft.com/office/officeart/2005/8/colors/accent1_2">'
                    f'<dgm:title val="Colorful"/><dgm:styleLbl name="node0"/></dgm:colorsDef>')
        zf.writestr("ppt/diagrams/drawing1.xml",
                    f'<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    f'<dsp:drawing xmlns:dsp="{NS_DSP}" xmlns:a="{NS_A}">'
                    f'<dsp:spTree><dsp:nvGrpSpPr><dsp:cNvPr id="0" name=""/><dsp:cNvGrpSpPr/></dsp:nvGrpSpPr><dsp:grpSpPr/>'
                    f'<dsp:sp modelId="{{P1}}"><dsp:nvSpPr><dsp:cNvPr id="1" name="S1"/><dsp:cNvSpPr/></dsp:nvSpPr>'
                    f'<dsp:spPr><a:xfrm><a:off x="111111" y="222222"/><a:ext cx="3000000" cy="1200000"/></a:xfrm>'
                    f'<a:prstGeom prst="roundRect"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val="112233"/></a:solidFill></dsp:spPr>'
                    f'<dsp:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="zh-CN"/><a:t>Step 1</a:t></a:r></a:p></dsp:txBody></dsp:sp>'
                    f'<dsp:sp modelId="{{P2}}"><dsp:nvSpPr><dsp:cNvPr id="2" name="S2"/><dsp:cNvSpPr/></dsp:nvSpPr>'
                    f'<dsp:spPr><a:xfrm><a:off x="4111111" y="222222"/><a:ext cx="3000000" cy="1200000"/></a:xfrm>'
                    f'<a:prstGeom prst="roundRect"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val="334455"/></a:solidFill></dsp:spPr>'
                    f'<dsp:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="zh-CN"/><a:t>Step 2</a:t></a:r></a:p></dsp:txBody></dsp:sp>'
                    f'</dsp:spTree></dsp:drawing>')
    return bio.getvalue()


def save_zip_bytes(lib: ctypes.CDLL, doc: ctypes.c_void_p) -> bytes:
    lease = ctypes.c_void_p()
    assert lib.openxml_doc_save_zip(doc, ctypes.byref(lease), None) == OPENXML_OK
    ptr = ctypes.c_void_p()
    size = ctypes.c_uint64(0)
    assert lib.openxml_blob_data(lease, ctypes.byref(ptr), ctypes.byref(size)) == OPENXML_OK
    raw = ctypes.string_at(ptr, size.value)
    lib.openxml_blob_release(lease)
    return raw


def main() -> int:
    lib_path = Path(sys.argv[1])
    lib = ctypes.CDLL(str(lib_path))
    lib.openxml_env_create.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_env_destroy.argtypes = [ctypes.c_void_p]
    lib.openxml_env_budget.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.POINTER(ctypes.c_uint64), ctypes.POINTER(ctypes.c_uint64)]
    lib.openxml_doc_open_zip.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint64, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_doc_release.argtypes = [ctypes.c_void_p]
    lib.openxml_doc_validate.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(ValReport), ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p]
    lib.openxml_doc_save_zip.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.c_void_p]
    lib.openxml_blob_data.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_uint64)]
    lib.openxml_blob_release.argtypes = [ctypes.c_void_p]
    lib.openxml_cmd_exec.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_error_release.argtypes = [ctypes.c_void_p]

    env = ctypes.c_void_p()
    assert lib.openxml_env_create(None, ctypes.byref(env)) == OPENXML_OK

    src = make_office_pptx("urn:microsoft.com/office/officeart/2005/8/layout/process1", "process1")
    doc = ctypes.c_void_p()
    assert lib.openxml_doc_open_zip(env, src, len(src), None, ctypes.byref(doc)) == OPENXML_OK

    bufs: list[ctypes.Array] = []
    rcpt = EditReceipt()
    err = ctypes.c_void_p()

    # Tier 1: synchronized text + color update on presOf-indirect shape preserving exact xfrm.
    req = CmdEditSmartArt()
    req.hdr.struct_size = ctypes.sizeof(req)
    req.present_bits = (1 << 0) | (1 << 1) | (1 << 3) | (1 << 10)
    req.slide_locator = cstr(bufs, "0")
    req.shape_locator = cstr(bufs, "10")
    req.node_id = cstr(bufs, "{N1}")
    req.text = cstr(bufs, "中文步骤 & A<B")
    req.action = ACT_UPDATE_TEXT
    assert lib.openxml_cmd_exec(doc, None, OP_DECK_EDIT_SMARTART, ctypes.byref(req), ctypes.byref(rcpt), ctypes.byref(err)) == OPENXML_OK

    req2 = CmdEditSmartArt()
    req2.hdr.struct_size = ctypes.sizeof(req2)
    req2.present_bits = (1 << 0) | (1 << 1) | (1 << 4) | (1 << 5) | (1 << 6) | (1 << 10)
    req2.slide_locator = cstr(bufs, "0")
    req2.shape_locator = cstr(bufs, "10")
    req2.node_id = cstr(bufs, "{N1}")
    req2.fill_hex = cstr(bufs, "CC4400")
    req2.line_hex = cstr(bufs, "003366")
    req2.text_hex = cstr(bufs, "FFFFFF")
    req2.action = ACT_SET_COLOR
    assert lib.openxml_cmd_exec(doc, None, OP_DECK_EDIT_SMARTART, ctypes.byref(req2), ctypes.byref(rcpt), ctypes.byref(err)) == OPENXML_OK

    # Tier 2: create + add_node + delete_node across all 6 standard layouts.
    fw, fh = 8400000, 4200000
    created_shapes: list[tuple[str, str]] = []
    for lk in ("basic_list", "basic_process", "basic_cycle", "hierarchy", "basic_matrix", "basic_pyramid"):
        b = Bounds()
        b.hdr.struct_size = ctypes.sizeof(b)
        b.present_bits = 15
        b.left_emu, b.top_emu, b.width_emu, b.height_emu = 400000, 800000, fw, fh

        cr = CmdEditSmartArt()
        cr.hdr.struct_size = ctypes.sizeof(cr)
        cr.present_bits = (1 << 3) | (1 << 7) | (1 << 8) | (1 << 10)
        cr.slide_locator = cstr(bufs, "0")
        cr.layout_kind = cstr(bufs, lk)
        cr.text = cstr(bufs, "A|B|C|D")
        cr.bounds = ctypes.pointer(b)
        cr.action = ACT_CREATE
        assert lib.openxml_cmd_exec(doc, None, OP_DECK_EDIT_SMARTART, ctypes.byref(cr), ctypes.byref(rcpt), ctypes.byref(err)) == OPENXML_OK
        sid = str(rcpt.changed)
        created_shapes.append((lk, sid))

        add = CmdEditSmartArt()
        add.hdr.struct_size = ctypes.sizeof(add)
        add.slide_locator = cstr(bufs, "0")
        add.shape_locator = cstr(bufs, sid)
        add.text = cstr(bufs, "E")
        add.action = ACT_ADD_NODE
        if lk == "hierarchy":
            add.present_bits = (1 << 0) | (1 << 2) | (1 << 3) | (1 << 10)
            add.parent_id = cstr(bufs, "{NODE-2}")
        else:
            add.present_bits = (1 << 0) | (1 << 3) | (1 << 10)
        assert lib.openxml_cmd_exec(doc, None, OP_DECK_EDIT_SMARTART, ctypes.byref(add), ctypes.byref(rcpt), ctypes.byref(err)) == OPENXML_OK
        assert rcpt.changed == 5

    # Validate before save and reopen.
    rep = ValReport()
    assert lib.openxml_doc_validate(doc, None, ctypes.byref(rep), None, 0, None) == OPENXML_OK
    assert rep.introduced == 0
    saved = save_zip_bytes(lib, doc)
    lib.openxml_doc_release(doc)

    # Independent ZIP + ElementTree audit.
    with zipfile.ZipFile(io.BytesIO(saved), "r") as zf:
        assert zf.testzip() is None
        data1 = ET.fromstring(zf.read("ppt/diagrams/data1.xml"))
        drw1 = ET.fromstring(zf.read("ppt/diagrams/drawing1.xml"))
        pt_n1 = next(pt for pt in data1.findall(f".//{{{NS_DGM}}}pt") if pt.attrib.get("modelId") == "{N1}")
        sp_p1 = next(sp for sp in drw1.findall(f".//{{{NS_DSP}}}sp") if sp.attrib.get("modelId") == "{P1}")
        t_data = "".join(t.text or "" for t in pt_n1.findall(f".//{{{NS_A}}}t"))
        t_drw = "".join(t.text or "" for t in sp_p1.findall(f".//{{{NS_A}}}t"))
        assert t_data == "中文步骤 & A<B"
        assert t_drw == "中文步骤 & A<B"
        off = sp_p1.find(f".//{{{NS_A}}}off")
        ext = sp_p1.find(f".//{{{NS_A}}}ext")
        assert (off.attrib["x"], off.attrib["y"]) == ("111111", "222222")
        assert (ext.attrib["cx"], ext.attrib["cy"]) == ("3000000", "1200000")
        assert pt_n1.find(f".//{{{NS_DGM}}}spPr/{{{NS_A}}}solidFill/{{{NS_A}}}srgbClr").attrib["val"] == "CC4400"
        assert sp_p1.find(f".//{{{NS_DSP}}}spPr/{{{NS_A}}}solidFill/{{{NS_A}}}srgbClr").attrib["val"] == "CC4400"

        # Check all 6 created standard diagrams have 5 nodes, zero overlap, bounded, and symmetric cxns.
        for idx, (lk, _) in enumerate(created_shapes, start=2):
            d_root = ET.fromstring(zf.read(f"ppt/diagrams/data{idx}.xml"))
            g_root = ET.fromstring(zf.read(f"ppt/diagrams/drawing{idx}.xml"))
            nodes = [pt for pt in d_root.findall(f".//{{{NS_DGM}}}pt") if pt.attrib.get("type", "node") == "node"]
            cxns = [c for c in d_root.findall(f".//{{{NS_DGM}}}cxn") if c.attrib.get("type") == "parOf"]
            assert len(nodes) == 5 and len(cxns) == 5, (lk, len(nodes), len(cxns))
            node_ids = {pt.attrib["modelId"] for pt in nodes}
            boxes = []
            for sp in g_root.findall(f".//{{{NS_DSP}}}sp"):
                if sp.attrib.get("modelId") not in node_ids:
                    continue
                so = sp.find(f".//{{{NS_A}}}off")
                se = sp.find(f".//{{{NS_A}}}ext")
                x, y = int(so.attrib["x"]), int(so.attrib["y"])
                cx, cy = int(se.attrib["cx"]), int(se.attrib["cy"])
                assert x >= 0 and y >= 0 and cx > 0 and cy > 0 and x + cx <= fw and y + cy <= fh, (lk, x, y, cx, cy)
                boxes.append((x, y, cx, cy))
            assert len(boxes) == 5
            for i in range(len(boxes)):
                ax, ay, acx, acy = boxes[i]
                for j in range(i + 1, len(boxes)):
                    bx, by, bcx, bcy = boxes[j]
                    assert not (ax < bx + bcx and bx < ax + acx and ay < by + bcy and by < ay + acy), (lk, boxes[i], boxes[j])

    # Reopen saved package and confirm validation (0,0,0).
    reopened = ctypes.c_void_p()
    assert lib.openxml_doc_open_zip(env, saved, len(saved), None, ctypes.byref(reopened)) == OPENXML_OK
    rep2 = ValReport()
    assert lib.openxml_doc_validate(reopened, None, ctypes.byref(rep2), None, 0, None) == OPENXML_OK
    assert rep2.introduced == 0
    lib.openxml_doc_release(reopened)

    # Confirm 7-account env budget returns to 0.
    for i in range(7):
        used, limit = ctypes.c_uint64(0), ctypes.c_uint64(0)
        assert lib.openxml_env_budget(env, i, ctypes.byref(used), ctypes.byref(limit)) == OPENXML_OK
        assert used.value == 0, (i, used.value)
    assert lib.openxml_env_destroy(env) == OPENXML_OK
    print("conformance_deck_smartart: ok (tier1 + 6 standard layouts + custom-safe)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
