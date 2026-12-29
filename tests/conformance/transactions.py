"""Read-back and delta checks across actual package transaction boundaries."""
import ctypes as C
from pathlib import Path
import sys

from flat_opc import H, P, U, read_zip, NS
from leases import String
from vectors import make

SHEET = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
WORD = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
TYPES = ('<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
         '<Default Extension="xml" ContentType="application/xml"/>'
         '<Default Extension="png" ContentType="image/png"/></Types>')
PART = "xl/worksheets/sheet1.xml"


class Report(C.Structure):
    _fields_ = [("historical", U), ("current", U), ("introduced", U),
                ("reported", C.c_uint32), ("truncated", C.c_uint32)]


class Issue(C.Structure):
    _fields_ = [("path", U), ("code", C.c_uint32), ("part", C.c_uint32),
                ("occurrence", C.c_uint32), ("added", C.c_uint32)]


def sheet(n):
    return f'<worksheet xmlns="{SHEET}">' + '<sheetData/>'*n + '</worksheet>'


def package(xml):
    return make([("[Content_Types].xml", TYPES), (PART, xml), ("xl/media/b.png", b"\x00\xFF\x23")])


def run(path):
    lib = C.CDLL(str(path.resolve()))
    lib.openxml_doc_open_zip.argtypes = [H, H, U, H, P]
    lib.openxml_doc_open_flat.argtypes = [H, H, U, C.c_uint32, H, P]
    lib.openxml_doc_save_zip.argtypes = [H, P, H]
    lib.openxml_blob_data.argtypes = [H, P, C.POINTER(U)]
    lib.openxml_doc_validate.argtypes = [H, H, C.POINTER(Report), C.POINTER(Issue), C.c_uint32, H]
    lib.openxml_tx_publish.argtypes = lib.openxml_tx_rollback_to.argtypes = [H, U]
    lib.openxml_package_validate.argtypes = [H, H, U]
    env, doc, tx, candidate = H(), H(), H(), U()
    assert not lib.openxml_env_create(None, C.byref(env))
    assert not lib.openxml_env_record(env, 1)

    def write(value, part=PART):
        key, data = part.encode(), value.encode()
        return lib.openxml_tx_write_xml(tx, C.byref(String(key, len(key), 0)),
                                        C.byref(String(data, len(data), 0)), None)

    def save(root):
        lease, buf, n = H(), H(), U()
        assert not lib.openxml_doc_save_zip(root, C.byref(lease), None)
        assert not lib.openxml_blob_data(lease, C.byref(buf), C.byref(n))
        result = read_zip(C.string_at(buf, n.value))
        lib.openxml_blob_release(lease)
        return result

    def check(handle, cap, expected):
        report, issues = Report(), (Issue*cap)()
        assert not lib.openxml_doc_validate(doc, handle, C.byref(report), issues if cap else None, cap, None)
        counts = tuple(getattr(report, k) for k, _ in Report._fields_)
        assert counts == expected, (counts, expected)
        return issues

    original = package(sheet(4))
    assert not lib.openxml_doc_open_zip(env, original, len(original), None, C.byref(doc))
    pinned = H()
    assert not lib.openxml_view_acquire(doc, C.byref(pinned))
    check(None, 0, (3, 3, 0, 0, 1))
    assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
    assert not write(sheet(5))
    check(tx, 0, (3, 4, 1, 0, 1))
    check(tx, 1, (3, 4, 1, 1, 1))
    issues = check(tx, 4, (3, 4, 1, 4, 0))
    assert [(r.occurrence, r.added) for r in issues] == [(1, 0), (2, 0), (3, 0), (4, 1)]
    assert lib.openxml_tx_prepare(tx, C.byref(candidate), None) == 1006 and not candidate.value
    assert save(doc) == read_zip(original)
    lib.openxml_tx_release(tx)

    assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
    assert not write(sheet(0))  # total errors fall, but the missing child is new
    check(tx, 1, (3, 1, 1, 1, 0))
    assert lib.openxml_tx_prepare(tx, C.byref(candidate), None) == 1006
    lib.openxml_tx_release(tx)

    assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
    assert not write(sheet(2))
    mark = U()
    assert not lib.openxml_tx_savepoint(tx, C.byref(mark))
    assert not write(sheet(7))
    assert not lib.openxml_tx_rollback_to(tx, mark)
    check(tx, 5, (3, 1, 0, 1, 0))
    assert not lib.openxml_tx_prepare(tx, C.byref(candidate), None)
    assert save(doc) == read_zip(original)
    assert not lib.openxml_tx_publish(tx, candidate)
    lib.openxml_tx_release(tx)
    check(None, 0, (3, 1, 0, 0, 1))
    expected = read_zip(original)
    expected[PART] = sheet(2).encode()
    assert save(doc) == expected
    replay = H()
    assert not lib.openxml_doc_replay(doc, C.byref(replay)) and save(replay) == expected
    lib.openxml_doc_release(replay)
    lib.openxml_doc_release(doc)

    old_part, addr, size = H(), H(), U()
    assert not lib.openxml_view_part(pinned, C.byref(String(PART.encode(), len(PART), 0)), C.byref(old_part), None)
    lib.openxml_view_release(pinned)
    assert not lib.openxml_blob_data(old_part, C.byref(addr), C.byref(size))
    assert C.string_at(addr, size.value) == sheet(4).encode()
    lib.openxml_blob_release(old_part)

    # Multiple deferred parts share neither their diagnostic path nor their
    # occurrence counter. Replace without requesting a report on the old root.
    rels = '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"/>'
    types = TYPES.replace('</Types>', '<Default Extension="rels" ContentType="application/xml"/></Types>')
    second = 'xl/worksheets/sheet2.xml'
    attrs = ''.join(f' extra{i}="0"' for i in range(48))
    wide = (f'<sheet xmlns="{SHEET}" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"'
            f'{attrs} name="abc" r:id="a" sheetId="bad"/>')
    buf = make([("[Content_Types].xml", types), ("_rels/.rels", rels), (PART, sheet(3)), (second, wide)])
    assert not lib.openxml_doc_open_zip(env, buf, len(buf), None, C.byref(doc))
    assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
    assert not lib.openxml_tx_savepoint(tx, C.byref(mark))
    assert not write(sheet(2))
    assert not write(wide.replace('sheetId="bad"', ''), second)
    issues = check(tx, 2, (3, 2, 1, 2, 0))
    assert [(i.part, i.code, i.added) for i in issues] == [(2, 4, 0), (3, 1, 1)]
    assert not lib.openxml_tx_rollback_to(tx, mark)
    check(tx, 1, (3, 3, 0, 1, 1))
    assert not write(sheet(2))
    assert not lib.openxml_tx_prepare(tx, C.byref(candidate), None)
    assert not lib.openxml_tx_publish(tx, candidate)
    lib.openxml_tx_release(tx)
    check(None, 0, (3, 2, 0, 0, 1))
    assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
    assert not write(sheet(3))  # still covered by the original two occurrences
    assert not lib.openxml_tx_prepare(tx, C.byref(candidate), None)
    assert not lib.openxml_tx_publish(tx, candidate)
    lib.openxml_tx_release(tx)
    check(None, 3, (3, 3, 0, 3, 0))
    lib.openxml_doc_release(doc)

    # Exercise the combined syntax/schema pass on a deferred XML replacement.
    # Fixing all historical issues proves this exact payload is clean. A
    # later edit must invalidate that proof and rollback must restore it.
    rows = ''.join(f'<row r="{i}"/>' for i in range(1, 21001))
    clean = sheet(1).replace('<sheetData/>', f'<sheetData>{rows}</sheetData>')
    assert len(clean) > 256 * 1024
    old = clean.replace('</worksheet>', '<sheetData/></worksheet>')
    large = make([("[Content_Types].xml", types), ("_rels/.rels", rels), (PART, old)])
    assert not lib.openxml_doc_open_zip(env, large, len(large), None, C.byref(doc))
    assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
    assert not lib.openxml_tx_savepoint(tx, C.byref(mark))
    assert write(clean[:-1]) == 1002  # a syntax error aborts the transaction
    lib.openxml_tx_release(tx)
    check(None, 0, (1, 1, 0, 0, 1))
    assert save(doc)[PART] == old.encode()
    assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
    assert not write(clean)
    check(tx, 0, (1, 0, 0, 0, 0))
    assert not lib.openxml_tx_savepoint(tx, C.byref(mark))
    assert not write(sheet(3))
    check(tx, 2, (1, 2, 1, 2, 0))
    assert not lib.openxml_tx_rollback_to(tx, mark)
    check(tx, 0, (1, 0, 0, 0, 0))
    assert not lib.openxml_tx_prepare(tx, C.byref(candidate), None)
    assert not lib.openxml_tx_publish(tx, candidate)
    lib.openxml_tx_release(tx)
    assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
    assert not write(old.replace('</worksheet>', '<sheetData/></worksheet>'))
    check(tx, 0, (1, 2, 1, 0, 1))
    assert lib.openxml_tx_prepare(tx, C.byref(candidate), None) == 1006
    lib.openxml_tx_release(tx)
    assert save(doc)[PART] == clean.encode()
    lib.openxml_doc_release(doc)

    # The LibreOffice workbook is also the input for the SDK and wheel
    # suites. Undo transient changes to both the sheet and the string table.
    source = (Path(__file__).resolve().parents[1] / "fixtures/compatibility/baseline.xlsx").read_bytes()
    before = read_zip(source)
    strings = "xl/sharedStrings.xml"
    table = before[strings].decode()
    cells = before[PART].decode()
    assert "Widgets" in table and "<v>3.5</v>" in cells
    assert not lib.openxml_doc_open_zip(env, source, len(source), None, C.byref(doc))
    assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
    assert not lib.openxml_tx_savepoint(tx, C.byref(mark))
    assert not write(table.replace("Widgets", "Transient"), strings)
    assert not write(cells.replace("<v>3.5</v>", "<v>99</v>"))
    nested = U()
    assert not lib.openxml_tx_savepoint(tx, C.byref(nested))
    assert not write(table.replace("Widgets", "Inner"), strings)
    assert not write(cells.replace("</sheetData>", '<row r="5"/></sheetData>'))
    assert not lib.openxml_tx_rollback_to(tx, mark)
    assert lib.openxml_tx_rollback_to(tx, nested) == 2001
    retry = table.replace("Gadgets", "Committed")
    assert not write(retry, strings)
    assert not lib.openxml_tx_prepare(tx, C.byref(candidate), None)
    assert save(doc) == before
    assert not lib.openxml_tx_publish(tx, candidate)
    lib.openxml_tx_release(tx)
    expected = {**before, strings: retry.encode()}
    assert save(doc) == expected
    assert not lib.openxml_doc_replay(doc, C.byref(replay)) and save(replay) == expected
    lib.openxml_doc_release(replay)
    lib.openxml_doc_release(doc)

    # A fragment has a writable selection, with read-only context.
    flat = (f'<pkg:package xmlns:pkg="{NS}">'
            f'<pkg:part pkg:name="/word/document.xml" pkg:contentType="application/xml">'
            f'<pkg:xmlData><w:document xmlns:w="{WORD}"><w:body/></w:document></pkg:xmlData></pkg:part>'
            f'<pkg:part pkg:name="/word/styles.xml" pkg:contentType="application/xml">'
            f'<pkg:xmlData><w:styles xmlns:w="{WORD}"/></pkg:xmlData></pkg:part></pkg:package>').encode()
    assert not lib.openxml_doc_open_flat(env, flat, len(flat), 1, None, C.byref(doc))
    before = save(doc)
    assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
    assert write("<x/>", "word/styles.xml") == 1007 and save(doc) == before
    lib.openxml_tx_release(tx)
    assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
    assert write(f'<w:document xmlns:w="{WORD}"/>', "word/document.xml") == 1002
    assert save(doc) == before
    lib.openxml_tx_release(tx)
    xml = f'<w:document xmlns:w="{WORD}"><w:body><w:p/></w:body></w:document>'
    assert not lib.openxml_tx_begin(doc, None, C.byref(tx))
    assert not write(xml, "word/document.xml")
    assert not lib.openxml_tx_prepare(tx, C.byref(candidate), None)
    assert not lib.openxml_tx_publish(tx, candidate)
    lib.openxml_tx_release(tx)
    before["word/document.xml"] = xml.encode()
    assert save(doc) == before
    lib.openxml_doc_release(doc)
    for hostile in (f'<dimension xmlns="{SHEET}" ref="A1:ZZZ99999999999999"/>',
                    f'<w:tblGrid xmlns:w="{WORD}" w:count="9999999999999999999"/>',
                    f'<w:tblGrid xmlns:w="{WORD}"><w:gridCol w:w="4294967296"/></w:tblGrid>'):
        buf = package(hostile)
        assert lib.openxml_package_validate(env, buf, len(buf)) == 3005
        assert lib.openxml_doc_open_zip(env, buf, len(buf), None, C.byref(doc)) == 3005 and not doc
    max_dimension = package(f'<dimension xmlns="{SHEET}" ref="A1:XFD1048576"/>')
    assert not lib.openxml_package_validate(env, max_dimension, len(max_dimension))
    assert not lib.openxml_env_destroy(env)
    print("Baseline multiset, report caps, private COW, replay, fragment permissions and bounded metadata OK")


if __name__ == "__main__":
    run(Path(sys.argv[1]))
