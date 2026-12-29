"""Exercise Flat OPC through the exported library, using external fixtures in place."""
import argparse
import ctypes as C
import io
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from xml.etree import ElementTree as ET
from zipfile import ZipFile

from vectors import make_golden, make

H = C.c_void_p
P = C.POINTER(H)
U = C.c_uint64
NS = "http://schemas.microsoft.com/office/2006/xmlPackage"


def read_zip(buf):
    with ZipFile(io.BytesIO(buf)) as z:
        assert z.testzip() is None
        return {name: z.read(name) for name in z.namelist()}


def office_roundtrips(convert):
    fixtures = Path(__file__).resolve().parents[1] / "fixtures/compatibility"
    word = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
    relation = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"
    with TemporaryDirectory() as folder:
        for ext, main in [("docx", "word/document.xml"), ("xlsx", "xl/workbook.xml"),
                          ("pptx", "ppt/presentation.xml")]:
            source = read_zip((fixtures / ("baseline." + ext)).read_bytes())
            cases = [None]
            if ext == "docx":
                cases += [[], [""], ["Hello Round-trip!"], [f"Para-{i}" for i in range(5)], ["Persist me"]]
            for paragraphs in cases:
                parts = source.copy()
                if paragraphs is not None:
                    doc = ET.Element(f"{{{word}}}document")
                    body = ET.SubElement(doc, f"{{{word}}}body")
                    for text in paragraphs:
                        p = ET.SubElement(body, f"{{{word}}}p")
                        run = ET.SubElement(p, f"{{{word}}}r")
                        ET.SubElement(run, f"{{{word}}}t").text = text
                    parts[main] = ET.tostring(doc, encoding="utf-8")
                flat = convert(make(parts.items()), "zip", "flat", repeat=3)
                package = convert(flat, "flat", "zip")
                path = Path(folder) / ("restored." + ext)
                path.write_bytes(package)
                assert path.stat().st_size > 100
                reopened = path.read_bytes()
                assert convert(reopened, "zip", "flat") == flat, (ext, paragraphs)
                after = read_zip(convert(reopened, "zip", "zip"))
                assert after == parts, (ext, paragraphs)
                links = ET.fromstring(after["_rels/.rels"])
                assert [r.get("Target").lstrip("/") for r in links if r.get("Type") == relation] == [main]
                root = ET.fromstring(after[main])
                if paragraphs is not None:
                    assert [t.text or "" for t in root.iter(f"{{{word}}}t")] == paragraphs


def run(library, samples):
    lib = C.CDLL(str(library.resolve()))
    lib.openxml_doc_open_flat.argtypes = [H, H, U, C.c_uint32, H, P]
    lib.openxml_doc_open_zip.argtypes = [H, H, U, H, P]
    lib.openxml_doc_save_flat.argtypes = lib.openxml_doc_save_zip.argtypes = [H, P, H]
    lib.openxml_blob_data.argtypes = [H, P, C.POINTER(U)]
    env = H()
    assert not lib.openxml_env_create(None, C.byref(env))

    def convert(data, source, target, session=0, *, repeat=1):
        doc, lease, addr, size, mode = H(), H(), H(), U(), C.c_uint32()
        if source == "flat":
            code = lib.openxml_doc_open_flat(env, data, len(data), session, None, C.byref(doc))
        else:
            code = lib.openxml_doc_open_zip(env, data, len(data), None, C.byref(doc))
        assert not code, (source, code)
        assert not lib.openxml_doc_session(doc, C.byref(mode)) and mode.value == session
        save = lib.openxml_doc_save_flat if target == "flat" else lib.openxml_doc_save_zip
        outputs = []
        for _ in range(repeat):
            assert not save(doc, C.byref(lease), None)
            outputs.append(lease)
            lease = H()
        lib.openxml_doc_release(doc)
        copies = []
        for lease in outputs:
            assert not lib.openxml_blob_data(lease, C.byref(addr), C.byref(size))
            copies.append(C.string_at(addr, size.value))
            lib.openxml_blob_release(lease)
        assert len(set(copies)) == 1
        result = copies[0]
        if target == "flat":
            assert ET.fromstring(result).tag == f"{{{NS}}}package"
        return result

    def roundtrip(buf):
        flat = convert(buf, "zip", "flat")
        before, after = read_zip(buf), read_zip(convert(flat, "flat", "zip"))
        assert before == after, [k for k in before if before[k] != after.get(k)]

    office_roundtrips(convert)
    corpus = json.loads(Path(__file__).with_name("golden.json").read_text())
    for case in corpus["cases"]:
        roundtrip(make_golden(case))
    roundtrip(make([("[Content_Types].xml", '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
                     '<Default Extension="xml" ContentType="application/xml"/></Types>'),
                    ("text.xml", b'<x label="pkg:plain">Some pkg:word</x>'),
                    ("reserved.xml", b'<?ox-prolog opaque?><x/>'),
                    ("odd.xml", b'\xef\xbb\xbf<?xml version="1.0"?>\r\n<!--a--><x/>\n')]))
    for sample in samples:
        data = sample.read_bytes()
        zipped = convert(data, "flat", "zip", 1)
        flat = convert(data, "flat", "flat", 1)
        assert read_zip(zipped) == read_zip(convert(flat, "flat", "zip", 1))
        parts = read_zip(zipped)
        source = ET.fromstring(data)
        assert len(parts) == len(source)+1
        for part in source:
            name = part.attrib[f"{{{NS}}}name"].lstrip("/")
            payload = part.find(f"{{{NS}}}xmlData")
            if payload is not None:
                assert ET.tostring(payload[0]).rstrip() == ET.tostring(ET.fromstring(parts[name])).rstrip(), name
        roundtrip(zipped)
        print(sample.name, len(parts)-1, "parts OK")

    prefix = f'<q:package xmlns:q="{NS}" xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">'
    xml = ('<q:part q:name="/word/document.xml" q:contentType="application/xml"><q:xmlData>'
           '<w:document><w:body/></w:document></q:xmlData></q:part>')
    end = '</q:package>'
    inherited = read_zip(convert((prefix+xml+end).encode(), "flat", "zip", 1))
    assert ET.fromstring(inherited["word/document.xml"]).tag.endswith("}document")
    binary = ('<q:part q:name="/data.bin" q:contentType="application/octet-stream">'
              '<q:binaryData>AA==</q:binaryData></q:part>')
    assert read_zip(convert((prefix+binary+end).encode(), "flat", "zip"))["data.bin"] == b"\0"
    for bad in ["not xml at all!!!", "", '<?xml version="1.0"?>' + prefix, "!!!not xml", "bad content!!!",
                '<root/>', '<?xml version="1.0"?>']:
        buf = bad.encode()
        doc = H()
        expected = 1002 if buf else 1001
        assert lib.openxml_doc_open_flat(env, buf, len(buf), 0, None, C.byref(doc)) == expected and not doc
    for bad in [prefix+xml.replace('q:name="/word/document.xml"', "")+end,
            prefix+xml.replace('q:contentType="application/xml"', "")+end,
            prefix+xml+xml+end, prefix+xml.replace("word/", "../")+end, prefix+end, prefix+xml.replace(
            "word/", "%2e%2e/")+end, prefix+xml.replace("<w:body/>", "</w:document><w:document>")+end,
            prefix+binary.replace("AA==","A===")+end, prefix+binary.replace("AA==","Ab==")+end,
            prefix+binary.replace("AA==","AAAA?")+end, prefix.replace(NS, "urn:false")+xml+end]:
        buf = bad.encode()
        doc = H()
        assert lib.openxml_doc_open_flat(env, buf, len(buf), 0, None, C.byref(doc)) and not doc
    # A failed import must not affect the next conversion in the same environment.
    assert read_zip(convert((prefix+binary+end).encode(), "flat", "zip"))["data.bin"] == b"\0"
    assert not lib.openxml_env_destroy(env)
    print("ZIP/Flat golden packages, declarations, inherited namespaces and malformed containers OK")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("library", type=Path)
    parser.add_argument("samples", type=Path, nargs="*")
    args = parser.parse_args()
    run(args.library, args.samples)
