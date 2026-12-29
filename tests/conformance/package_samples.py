"""Small, deterministic ZIP fixtures for rejection and same-process recovery."""
from io import BytesIO
from zipfile import ZipFile, ZipInfo


def samples():
    def archive(entries):
        data = BytesIO()
        with ZipFile(data, "w") as z:
            for name, value in entries:
                z.writestr(ZipInfo(name), value)
        return data.getvalue()

    types = ('[Content_Types].xml', '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
             '<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.'
             'wordprocessingml.document.main+xml"/></Types>')
    root = ('_rels/.rels', '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/'
            'officeDocument" Target="word/document.xml"/></Relationships>')
    body = ('word/document.xml', '<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">'
            '<w:body><w:p><w:r><w:t>recovery-marker</w:t></w:r></w:p></w:body></w:document>')
    valid = archive([types, root, body])
    return valid, {
        "not-zip": b"not an Office package",
        "truncated-directory": valid[:-22],
        "missing-types": archive([root, body]),
        "broken-types": archive([(types[0], "<Types>"), root, body]),
        "broken-relationships": archive([types, (root[0], "<Relationships>"), body]),
        "missing-document": archive([types, root]),
    }
