"""Exercise structured OMML flat-indexed node pool read/write, round-trip and security limits."""
import ctypes as C
import sys
import time
from xml.etree import ElementTree as ET

from flat_opc import H, U, read_zip
from leases import String
from sheet_matrix import Book, Slice, pinned, string
from transactions import Report
from vectors import make
from word_text import B, HEADER, I, MAIN, Edit, source

INSERT_OMML = 0x01050009
INSPECT_OMML = 0x010A0001

NONE = 0xFFFFFFFF
(K_ROOT, K_RUN, K_FRAC, K_RAD, K_SUP, K_SUB, K_MATRIX, K_DELIM,
 K_NARY, K_SUB_SUP, K_LIM_LOW, K_LIM_UPP, K_GROUP) = range(13)
(R_NONE, R_BODY, R_NUM, R_DEN, R_RAD_E, R_BASE, R_SUP, R_SUB, R_DEG, R_LIM) = range(10)
FRAC_BAR, FRAC_SKEWED, FRAC_LINEAR, FRAC_NO_BAR = range(4)
DISP_INLINE, DISP_DISPLAY = 0, 1
POS_BEFORE, POS_AFTER, POS_AT_OFFSET = 0, 1, 2
TRI_UNSET, TRI_NO, TRI_YES = 0, 1, 2
STYLE_NORMAL, STYLE_BOLD, STYLE_ITALIC, STYLE_BOLD_ITALIC = range(4)

MATH_NS = "http://schemas.openxmlformats.org/officeDocument/2006/math"
STRICT_W = "http://purl.oclc.org/ooxml/wordprocessingml/main"
STRICT_M = "http://purl.oclc.org/ooxml/officeDocument/math"
STRICT_REL = "http://purl.oclc.org/ooxml/officeDocument/relationships"
STRICT_PKGREL = "http://schemas.openxmlformats.org/package/2006/relationships"
M = "{" + MATH_NS + "}"
WORD = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"


class OmmlNode(C.Structure):
    _fields_ = [
        ("kind", C.c_uint16), ("role", C.c_uint16),
        ("parent_idx", I), ("first_child_idx", I), ("next_sibling_idx", I),
        ("text_offset", I), ("text_len", I), ("props_idx", I), ("flags", I),
    ]


class OmmlProps(C.Structure):
    _fields_ = HEADER + [
        ("begin_char_utf32", I), ("end_char_utf32", I),
        ("matrix_rows", C.c_uint16), ("matrix_cols", C.c_uint16),
        ("frac_type", B), ("delim_grow", B), ("rad_hide_deg", B), ("script_style", B),
    ]


class OmmlTree(C.Structure):
    _fields_ = HEADER + [
        ("nodes", Slice), ("utf8_pool", String), ("props_pool", Slice),
        ("max_depth_limit", I), ("display_mode", B), ("_tail", B * 3),
    ]


class InsertOmml(C.Structure):
    _fields_ = HEADER + [
        ("anchor_locator", String), ("tree", C.POINTER(OmmlTree)),
        ("insert_position", I), ("char_offset_utf8", I),
    ]


class InspectOmml(C.Structure):
    _fields_ = HEADER + [("anchor_locator", String)]


class ValueNode(C.Structure):
    _fields_ = [
        ("integer_value", C.c_int64),
        ("number_value", C.c_double),
        ("parent_idx", I),
        ("key_offset", I), ("key_len", I),
        ("text_offset", I), ("text_len", I),
        ("kind", B), ("reserved", B), ("flags", C.c_uint16),
    ]


class RawString(C.Structure):
    _fields_ = [("ptr", H), ("byte_len", I), ("reserved", I)]


class ResultView(C.Structure):
    _fields_ = HEADER + [("revision", U), ("nodes", Slice), ("utf8_pool", RawString)]


class Builder:
    def __init__(self, display=DISP_INLINE, max_depth=64):
        self.nodes = []
        self.props = []
        self.pool = bytearray()
        self.stack = []
        self.last = []
        self.display = display
        self.max_depth = max_depth
        self.begin(K_ROOT, R_NONE)

    def _props(self, bits=0, **kw):
        p = OmmlProps(size=C.sizeof(OmmlProps), bits=bits, **kw)
        idx = len(self.props)
        self.props.append(p)
        return idx

    def _node(self, kind, role, text=b"", props_idx=NONE):
        idx = len(self.nodes)
        parent = self.stack[-1] if self.stack else NONE
        off = len(self.pool)
        self.pool.extend(text)
        n = OmmlNode(kind=kind, role=role, parent_idx=parent,
                     first_child_idx=NONE, next_sibling_idx=NONE,
                     text_offset=off, text_len=len(text), props_idx=props_idx, flags=0)
        self.nodes.append(n)
        if self.stack:
            prev = self.last[-1]
            if prev == NONE:
                self.nodes[parent].first_child_idx = idx
            else:
                self.nodes[prev].next_sibling_idx = idx
            self.last[-1] = idx
        return idx

    def begin(self, kind, role, props_idx=NONE):
        idx = self._node(kind, role, props_idx=props_idx)
        self.stack.append(idx)
        self.last.append(NONE)
        return self

    def end(self):
        self.stack.pop()
        self.last.pop()
        return self

    def run(self, role, text, style=None):
        pidx = NONE if style is None else self._props(bits=1 << 7, script_style=style)
        self._node(K_RUN, role, text.encode("utf-8"), pidx)
        return self

    def frac(self, role, frac_type=FRAC_BAR):
        return self.begin(K_FRAC, role, self._props(bits=1 << 4, frac_type=frac_type))

    def rad(self, role, hide_deg=True):
        return self.begin(K_RAD, role, self._props(bits=1 << 6, rad_hide_deg=TRI_YES if hide_deg else TRI_NO))

    def sup(self, role):
        return self.begin(K_SUP, role)

    def sub(self, role):
        return self.begin(K_SUB, role)

    def sub_sup(self, role):
        return self.begin(K_SUB_SUP, role)

    def matrix(self, role, rows, cols):
        return self.begin(K_MATRIX, role, self._props(bits=(1 << 2) | (1 << 3), matrix_rows=rows, matrix_cols=cols))

    def delim(self, role, beg, end, grow=True):
        bits = (1 << 0) | (1 << 1) | (1 << 5)
        return self.begin(K_DELIM, role, self._props(
            bits=bits, begin_char_utf32=beg, end_char_utf32=end, delim_grow=TRI_YES if grow else TRI_NO))

    def nary(self, role, op=0x222B, grow=True):
        return self.begin(K_NARY, role, self._props(
            bits=(1 << 0) | (1 << 5), begin_char_utf32=op, delim_grow=TRI_YES if grow else TRI_NO))

    def lim_low(self, role):
        return self.begin(K_LIM_LOW, role)

    def lim_upp(self, role):
        return self.begin(K_LIM_UPP, role)

    def group(self, role):
        return self.begin(K_GROUP, role)

    def build(self):
        assert len(self.stack) == 1
        nodes_arr = (OmmlNode * len(self.nodes))(*self.nodes)
        pool_bytes = bytes(self.pool)
        bits = (1 << 1) | (1 << 2)
        props_arr = None
        props_sl = Slice()
        if self.props:
            bits |= 1 << 0
            props_arr = (OmmlProps * len(self.props))(*self.props)
            props_sl = Slice(C.cast(props_arr, H), len(self.props), C.sizeof(OmmlProps))
        tree = OmmlTree(
            size=C.sizeof(OmmlTree), bits=bits,
            nodes=Slice(C.cast(nodes_arr, H), len(self.nodes), C.sizeof(OmmlNode)),
            utf8_pool=string(pool_bytes.decode("utf-8")),
            props_pool=props_sl,
            max_depth_limit=self.max_depth,
            display_mode=self.display,
        )
        # Keep backing buffers alive alongside tree.
        return tree, (nodes_arr, props_arr, pool_bytes)


def clean_source(body):
    parts = read_zip(source(body))
    parts["word/fontTable.xml"] = f'<w:fonts xmlns:w="{WORD}"><w:font w:name="Arial"/></w:fonts>'.encode()
    return make(parts.items())


def assert_valid_zero(lib, doc):
    report = Report()
    assert not lib.openxml_doc_validate(doc.doc, None, C.byref(report), None, 0, None)
    assert (report.historical, report.current, report.introduced) == (0, 0, 0), (
        report.historical, report.current, report.introduced
    )


def exec_insert(doc, locator, tree, pos=POS_AFTER, offset=None, expected=0):
    bits = 1 if offset is not None else 0
    req = InsertOmml(
        size=C.sizeof(InsertOmml), bits=bits,
        anchor_locator=string(locator), tree=C.pointer(tree),
        insert_position=pos, char_offset_utf8=offset or 0,
    )
    before = doc.revision()
    receipt = Edit()
    code = doc.lib.openxml_cmd_exec(doc.doc, None, INSERT_OMML, C.byref(req), C.byref(receipt), None)
    assert code == expected, (code, expected)
    if code == 0:
        assert doc.revision() == before + 1 and (receipt.changed, receipt.revision) == (1, doc.revision())
    else:
        assert doc.revision() == before


def decode_value_tree(rv):
    pool = C.string_at(rv.utf8_pool.ptr, rv.utf8_pool.byte_len) if rv.utf8_pool.byte_len else b""
    stride = rv.nodes.stride
    nodes = [ValueNode.from_address(rv.nodes.ptr + i * stride) for i in range(rv.nodes.length)]
    children = [[] for _ in nodes]
    for i, n in enumerate(nodes):
        if n.parent_idx != NONE:
            children[n.parent_idx].append(i)

    def build(idx):
        n = nodes[idx]
        if n.kind == 6:
            return None
        if n.kind == 5:
            return bool(n.integer_value)
        if n.kind == 3:
            return n.integer_value
        if n.kind == 4:
            return n.number_value
        if n.kind == 2:
            return pool[n.text_offset:n.text_offset + n.text_len].decode("utf-8")
        if n.kind == 1:
            return [build(c) for c in children[idx]]
        if n.kind == 0:
            return {
                pool[nodes[c].key_offset:nodes[c].key_offset + nodes[c].key_len].decode("utf-8"): build(c)
                for c in children[idx]
            }
        raise ValueError(n.kind)

    return build(0)


def inspect(lib, doc, locator="document", view=None):
    owned = False
    if view is None:
        view = H()
        assert not lib.openxml_view_acquire(doc.doc, C.byref(view))
        owned = True
    try:
        q = InspectOmml(size=C.sizeof(InspectOmml), anchor_locator=string(locator))
        res = H()
        assert not lib.openxml_view_exec(view, INSPECT_OMML, C.byref(q), C.byref(res), None)
        try:
            ptr = lib.openxml_result_as_value(res)
            rv = ResultView.from_address(ptr)
            return decode_value_tree(rv)
        finally:
            lib.openxml_result_release(res)
    finally:
        if owned:
            lib.openxml_view_release(view)


def builder_from_inspected(eq):
    b = Builder(display=DISP_DISPLAY if eq["display_mode"] == "DISPLAY" else DISP_INLINE)
    b.nodes.clear()
    b.props.clear()
    b.pool = bytearray(eq["utf8_pool"].encode("utf-8"))
    b.stack = [0]
    b.last = [NONE]
    style_map = {"NORMAL": 0, "BOLD": 1, "ITALIC": 2, "BOLD_ITALIC": 3}
    frac_map = {"BAR": 0, "SKEWED": 1, "LINEAR": 2, "NO_BAR": 3}
    for p in eq["props_pool"]:
        bits = 0
        kw = {}
        if "begin_char_utf32" in p:
            bits |= 1 << 0; kw["begin_char_utf32"] = p["begin_char_utf32"]
        if "end_char_utf32" in p:
            bits |= 1 << 1; kw["end_char_utf32"] = p["end_char_utf32"]
        if "matrix_rows" in p:
            bits |= 1 << 2; kw["matrix_rows"] = p["matrix_rows"]
        if "matrix_cols" in p:
            bits |= 1 << 3; kw["matrix_cols"] = p["matrix_cols"]
        if "frac_type" in p:
            bits |= 1 << 4; kw["frac_type"] = frac_map[p["frac_type"]]
        if "delim_grow" in p:
            bits |= 1 << 5; kw["delim_grow"] = TRI_YES if p["delim_grow"] else TRI_NO
        if "rad_hide_deg" in p:
            bits |= 1 << 6; kw["rad_hide_deg"] = TRI_YES if p["rad_hide_deg"] else TRI_NO
        if "script_style" in p:
            bits |= 1 << 7; kw["script_style"] = style_map[p["script_style"]]
        b.props.append(OmmlProps(size=C.sizeof(OmmlProps), bits=bits, **kw))
    for n in eq["nodes"]:
        b.nodes.append(OmmlNode(
            kind=n["kind_id"], role=n["role_id"],
            parent_idx=NONE if n["parent_idx"] < 0 else n["parent_idx"],
            first_child_idx=NONE if n["first_child_idx"] < 0 else n["first_child_idx"],
            next_sibling_idx=NONE if n["next_sibling_idx"] < 0 else n["next_sibling_idx"],
            text_offset=n["text_offset"], text_len=n["text_len"],
            props_idx=NONE if n["props_idx"] < 0 else n["props_idx"],
            flags=0,
        ))
    return b


def quadratic_roundtrip(lib, env):
    b = Builder(display=DISP_DISPLAY)
    b.run(R_BODY, "x=")
    b.frac(R_BODY, FRAC_BAR)
    b.run(R_NUM, "-b±")
    b.rad(R_NUM, hide_deg=True)
    b.sup(R_RAD_E).run(R_BASE, "b").run(R_SUP, "2").end()
    b.run(R_RAD_E, "-4ac")
    b.end()
    b.run(R_DEN, "2a")
    b.end()
    tree, _keep = b.build()
    orig = clean_source('<x:p q:paraId="10000001"><x:r><x:t>Quadratic formula:</x:t></x:r></x:p>')
    with Book(lib, env, orig) as doc:
        exec_insert(doc, "10000001", tree, POS_AFTER)
        assert_valid_zero(lib, doc)
        saved = doc.save()
    with Book(lib, env, saved) as reopened:
        data = inspect(lib, reopened)
        assert data["count"] == 1
        eq = data["equations"][0]
        assert eq["display_mode"] == "DISPLAY"
        assert len(eq["nodes"]) == 10
        assert eq["utf8_pool"] == "x=-b±b2-4ac2a"
        assert [n["kind"] for n in eq["nodes"]] == [
            "ROOT", "RUN", "FRAC", "RUN", "RAD", "SUP", "RUN", "RUN", "RUN", "RUN"
        ]
        # Re-insert inspected AST and assert byte-identical OMML XML!
        rb = builder_from_inspected(eq)
        rtree, _rkeep = rb.build()
        exec_insert(reopened, "p:1", rtree, POS_AFTER)
        data2 = inspect(lib, reopened)
        assert data2["count"] == 2
        assert data2["equations"][0]["xml"] == data2["equations"][1]["xml"]
        assert_valid_zero(lib, reopened)


def matrix_and_cases_roundtrip(lib, env):
    bm = Builder(display=DISP_DISPLAY)
    bm.delim(R_BODY, ord("["), ord("]"), grow=True)
    bm.matrix(R_BODY, 2, 2)
    bm.run(R_BODY, "a", style=STYLE_BOLD).run(R_BODY, "b").run(R_BODY, "c").run(R_BODY, "d")
    bm.end().end()
    tm, _km = bm.build()

    bc = Builder(display=DISP_DISPLAY)
    bc.delim(R_BODY, ord("{"), 0, grow=True)  # Empty endChr
    bc.matrix(R_BODY, 2, 2)
    bc.run(R_BODY, "x")
    bc.frac(R_BODY, FRAC_BAR).run(R_NUM, "1").run(R_DEN, "2").end()
    bc.run(R_BODY, "y")
    bc.group(R_BODY).run(R_BODY, "0").run(R_BODY, "+").run(R_BODY, "1").end()
    bc.end().end()
    tc, _kc = bc.build()

    orig = clean_source('<x:p q:paraId="20000001"><x:r><x:t>Matrices:</x:t></x:r></x:p>')
    with Book(lib, env, orig) as doc:
        exec_insert(doc, "20000001", tm, POS_AFTER)
        exec_insert(doc, "p:1", tc, POS_AFTER)
        assert_valid_zero(lib, doc)
        saved = doc.save()
    with Book(lib, env, saved) as reopened:
        data = inspect(lib, reopened)
        assert data["count"] == 2
        assert data["equations"][0]["props_pool"][1]["matrix_rows"] == 2
        assert data["equations"][0]["props_pool"][1]["matrix_cols"] == 2
        # Verify byte-identical re-serialization for both matrix and braced cases.
        for idx, eq in enumerate(data["equations"]):
            rb = builder_from_inspected(eq)
            rtree, _rk = rb.build()
            exec_insert(reopened, "p:0", rtree, POS_AFTER)
        data2 = inspect(lib, reopened)
        assert data2["count"] == 4
        assert data2["equations"][0]["xml"] in [e["xml"] for e in data2["equations"][2:]]
        assert data2["equations"][1]["xml"] in [e["xml"] for e in data2["equations"][2:]]
        assert '<m:endChr m:val=""/>' in data["equations"][1]["xml"]
        assert '<m:sty m:val="b"/>' in data["equations"][0]["xml"]


def integral_limit_and_subsup(lib, env):
    bi = Builder(display=DISP_DISPLAY)
    bi.nary(R_BODY, 0x222B, grow=True)
    bi.run(R_SUB, "0").run(R_SUP, "1")
    bi.sup(R_BODY).run(R_BASE, "x").run(R_SUP, "2").end()
    bi.run(R_BODY, " dx")
    bi.end()
    ti, _ki = bi.build()

    bindef = Builder(display=DISP_DISPLAY)
    bindef.nary(R_BODY, 0x222B, grow=True).run(R_BODY, "f(x) dx").end()
    tindef, _kindef = bindef.build()

    blim = Builder(display=DISP_DISPLAY)
    blim.lim_low(R_BODY).run(R_BASE, "lim").run(R_LIM, "x → a").end()
    blim.run(R_BODY, " (x+1)")
    tlim, _klim = blim.build()

    bss = Builder(display=DISP_INLINE)
    bss.sub_sup(R_BODY).run(R_BASE, "T").run(R_SUB, "i").run(R_SUP, "2").end()
    tss, _kss = bss.build()

    orig = clean_source('<x:p q:paraId="30000001"><x:r><x:t>Calculus:</x:t></x:r></x:p>')
    with Book(lib, env, orig) as doc:
        exec_insert(doc, "30000001", ti, POS_AFTER)
        exec_insert(doc, "p:1", tindef, POS_AFTER)
        exec_insert(doc, "p:2", tlim, POS_AFTER)
        exec_insert(doc, "p:0", tss, POS_AFTER)
        assert_valid_zero(lib, doc)
        saved = doc.save()
    with Book(lib, env, saved) as reopened:
        data = inspect(lib, reopened)
        assert data["count"] == 4
        assert "<m:nary>" in data["equations"][1]["xml"]
        assert "<m:subHide m:val=\"1\"/>" in data["equations"][2]["xml"]
        assert "<m:supHide m:val=\"1\"/>" in data["equations"][2]["xml"]
        assert "<m:limLow>" in data["equations"][3]["xml"] and "x → a" in data["equations"][3]["xml"]
        assert "<m:sSubSup>" in data["equations"][0]["xml"]
        # Re-insert definite integral and verify exact XML equality.
        rb = builder_from_inspected(data["equations"][1])
        rt, _rk = rb.build()
        exec_insert(reopened, "p:0", rt, POS_AFTER)
        data2 = inspect(lib, reopened, "p:1")
        assert data2["equations"][0]["xml"] == data["equations"][1]["xml"]


def positions_strict_and_t09(lib, env):
    png = b"\x89PNG\r\n\x1a\n" + b"\x00" * 12
    parts = read_zip(clean_source(
        '<x:p q:paraId="40000001"><x:r><x:rPr><x:b/></x:rPr><x:t>前缀公式后缀</x:t></x:r></x:p>'
    ))
    parts["word/media/keep.png"] = png
    parts["word/_rels/document.xml.rels"] = parts["word/_rels/document.xml.rels"].replace(
        b"</Relationships>",
        b'<Relationship Id="rImg" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="media/keep.png"/></Relationships>',
    )
    orig = make(parts.items())
    b = Builder(display=DISP_INLINE)
    b.frac(R_BODY).run(R_NUM, "a").run(R_DEN, "b").end()
    t, _k = b.build()

    with Book(lib, env, orig) as doc:
        # Mid-UTF8 codepoint offset (1 inside 3-byte '前') must be rejected.
        exec_insert(doc, "40000001", t, POS_AT_OFFSET, offset=1, expected=1001)
        # Valid offset 6 sits exactly between '前缀' and '公式后缀'.
        exec_insert(doc, "40000001", t, POS_AT_OFFSET, offset=6)
        assert_valid_zero(lib, doc)
        saved = doc.save()
    saved_parts = read_zip(saved)
    assert saved_parts["word/media/keep.png"] == png
    doc_xml = ET.fromstring(saved_parts[MAIN])
    p = doc_xml.find(f"{{{WORD}}}body/{{{WORD}}}p")
    texts = [el.text for el in p.iter(f"{{{WORD}}}t")]
    assert texts == ["前缀", "公式后缀"], texts

    # Strict OOXML namespace round-trip.
    sparts = {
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
            f'<w:document xmlns:w="{STRICT_W}" xmlns:w14="http://schemas.microsoft.com/office/word/2010/wordml">'
            '<w:body><w:p w14:paraId="50000001"><w:r><w:t>Strict math</w:t></w:r></w:p><w:sectPr/></w:body></w:document>'
        ).encode(),
    }
    with Book(lib, env, make(sparts.items())) as sdoc:
        exec_insert(sdoc, "50000001", t, POS_AFTER)
        saved_s = sdoc.save()
    assert STRICT_M.encode() in read_zip(saved_s)[MAIN]


def adversarial_cancel_and_view_isolation(lib, env):
    orig = clean_source('<x:p q:paraId="60000001"><x:r><x:t>Security</x:t></x:r></x:p>')
    with Book(lib, env, orig) as doc, pinned(doc) as old_view:
        # 1. Deep nesting > default 64 rejected in O(N).
        b = Builder(display=DISP_INLINE, max_depth=64)
        for _ in range(70):
            b.group(R_BODY)
        b.run(R_BODY, "x")
        for _ in range(70):
            b.end()
        t_deep, _kd = b.build()
        exec_insert(doc, "60000001", t_deep, POS_AFTER, expected=1001)

        # 2. Large 10,000-node wide pool succeeds cleanly in bounded time (O(N)).
        bw = Builder(display=DISP_INLINE)
        for i in range(9999):
            bw.run(R_BODY, "x")
        tw, _kw = bw.build()
        t0 = time.perf_counter()
        exec_insert(doc, "60000001", tw, POS_AFTER, expected=0)
        elapsed = time.perf_counter() - t0
        assert elapsed < 2.0, f"10k OMML pool too slow: {elapsed:.3f}s"

        # 3. Pinned view still sees 0 equations while current doc sees 1.
        assert inspect(lib, doc, view=old_view)["count"] == 0
        assert inspect(lib, doc)["count"] == 1

        # 4. Cooperative cancellation returns 4001 without mutating doc.
        bs = Builder(display=DISP_INLINE)
        bs.run(R_BODY, "y")
        ts, _ks = bs.build()
        cancel, receipt = H(), Edit()
        assert not lib.openxml_cancel_create(env, C.byref(cancel))
        assert not lib.openxml_cancel_request(cancel)
        req = InsertOmml(size=C.sizeof(InsertOmml), anchor_locator=string("60000001"),
                         tree=C.pointer(ts), insert_position=POS_AFTER)
        try:
            assert lib.openxml_cmd_exec_cancelable(doc.doc, None, INSERT_OMML, C.byref(req),
                                                   C.byref(receipt), None, cancel) == 4001
        finally:
            lib.openxml_cancel_release(cancel)
        assert inspect(lib, doc)["count"] == 1

        # 5. rad_hide_deg=YES with explicit DEG child rejected.
        br = Builder(display=DISP_INLINE)
        br.rad(R_BODY, hide_deg=True).run(R_DEG, "3").run(R_RAD_E, "x").end()
        tr, _kr = br.build()
        exec_insert(doc, "60000001", tr, POS_AFTER, expected=1001)


def main():
    lib = C.CDLL(sys.argv[1])
    lib.openxml_env_create.argtypes = [H, C.POINTER(H)]
    lib.openxml_env_destroy.argtypes = [H]
    lib.openxml_cancel_create.argtypes = [H, C.POINTER(H)]
    lib.openxml_cancel_request.argtypes = [H]
    lib.openxml_cancel_release.argtypes = [H]
    lib.openxml_cmd_exec_cancelable.argtypes = [H, H, C.c_uint32, H, H, H, H]
    lib.openxml_doc_validate.argtypes = [H, H, H, H, C.c_uint32, H]
    lib.openxml_view_acquire.argtypes = [H, C.POINTER(H)]
    lib.openxml_view_release.argtypes = [H]
    lib.openxml_view_exec.argtypes = [H, C.c_uint32, H, C.POINTER(H), H]
    lib.openxml_result_as_value.argtypes = [H]
    lib.openxml_result_as_value.restype = H
    lib.openxml_result_release.argtypes = [H]
    env = H()
    assert not lib.openxml_env_create(None, C.byref(env))
    try:
        quadratic_roundtrip(lib, env)
        matrix_and_cases_roundtrip(lib, env)
        integral_limit_and_subsup(lib, env)
        positions_strict_and_t09(lib, env)
        adversarial_cancel_and_view_isolation(lib, env)
    finally:
        assert not lib.openxml_env_destroy(env)
    print("word_math: 5/5 scenarios passed")


if __name__ == "__main__":
    main()
