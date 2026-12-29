"""Independent ZIP reader for the C runtime's ownership and compressed-frame contract."""
import ctypes as C
import io
import zipfile


class String(C.Structure):
    _fields_ = [("ptr", C.c_char_p), ("length", C.c_uint32), ("reserved", C.c_uint32)]


def roundtrip(lib, env, data):
    handle = C.c_void_p
    ptr = C.POINTER(handle)
    lib.openxml_doc_open_zip.argtypes = [handle, handle, C.c_uint64, handle, ptr]
    lib.openxml_doc_part.argtypes = [handle, C.POINTER(String), ptr, handle]
    lib.openxml_doc_save_zip.argtypes = [handle, ptr, handle]
    lib.openxml_blob_data.argtypes = [handle, ptr, C.POINTER(C.c_uint64)]
    lib.openxml_blob_release.argtypes = [handle]
    lib.openxml_doc_release.argtypes = [handle]
    doc, output = handle(), handle()
    buf = C.create_string_buffer(data)
    assert not lib.openxml_doc_open_zip(env, buf, len(data), None, C.byref(doc))
    C.memset(buf, 0, len(data))
    leases = []
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        for name in archive.namelist():
            uri = ("/" + name).encode()
            key = String(uri, len(uri), 0)
            pair = (handle(), handle())
            for lease in pair:
                assert not lib.openxml_doc_part(doc, C.byref(key), C.byref(lease), None)
            leases.append((pair, archive.read(name)))
    assert not lib.openxml_doc_save_zip(doc, C.byref(output), None)
    lib.openxml_doc_release(doc)
    assert lib.openxml_env_destroy(env) == 3003

    def read(lease):
        address, size = handle(), C.c_uint64()
        assert not lib.openxml_blob_data(lease, C.byref(address), C.byref(size))
        return address.value, C.string_at(address, size.value)

    saved = read(output)[1]
    lib.openxml_blob_release(output)
    for (a, b), expected in leases:
        assert read(a) == read(b) and read(a)[1] == expected
        lib.openxml_blob_release(a)
        assert read(b)[1] == expected
        lib.openxml_blob_release(b)
    return saved
