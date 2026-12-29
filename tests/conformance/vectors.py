"""Language-neutral OPC vectors and an independent part/stream comparator."""
import argparse
import base64
import binascii
import ctypes as C
from hashlib import sha256
import io
import json
from pathlib import Path
import struct
import warnings
import zipfile

HERE = Path(__file__).resolve().parent


def make(parts, compression=zipfile.ZIP_DEFLATED):
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as z:
        for key, data in parts:
            info = zipfile.ZipInfo(key, (2000, 1, 1, 0, 0, 0))
            z.writestr(info, data, compress_type=compression, compresslevel=6)
    return buf.getvalue()


def make_golden(case):
    # Raw passthrough depends on the original deflate frame. zlib and zlib-ng
    # can encode the same pixels differently, so embed the source frame and
    # verify against the independent, unchanged raw and decoded digests.
    buf = io.BytesIO()
    frames = {}
    with zipfile.ZipFile(buf, "w") as z:
        for part in case["parts"]:
            name = part["path"]
            info = zipfile.ZipInfo(name, (2000, 1, 1, 0, 0, 0))
            data = part["xml"].encode() if "xml" in part else base64.b64decode(part["base64"])
            if "raw_deflate_hex" in part:
                frames[name] = data
                z.writestr(info, bytes.fromhex(part["raw_deflate_hex"]), compress_type=zipfile.ZIP_STORED)
            else:
                z.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=6)
    archive = bytearray(buf.getvalue())
    with zipfile.ZipFile(buf) as z:
        central = z.start_dir
        for entry in z.infolist():
            if entry.filename in frames:
                data = frames[entry.filename]
                for header in (entry.header_offset, central + 2):
                    struct.pack_into("<H", archive, header + 8, zipfile.ZIP_DEFLATED)
                    struct.pack_into("<III", archive, header + 14, binascii.crc32(data), entry.compress_size, len(data))
            central += 46 + sum(struct.unpack_from("<HHH", archive, central + 28))
    return bytes(archive)


def compare(case, data):
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        if len(z.namelist()) != len(set(z.namelist())):
            raise ValueError("duplicate part")
        for part in case["parts"]:
            key = part["path"]
            if sha256(z.read(key)).hexdigest() != part["sha256"]:
                raise ValueError(f"{case['name']}: changed {key}")
            if "raw_sha256" in part:
                e = z.getinfo(key)
                begin = e.header_offset + 30 + sum(struct.unpack_from("<HH", data, e.header_offset+26))
                if sha256(data[begin:begin+e.compress_size]).hexdigest() != part["raw_sha256"]:
                    raise ValueError(f"{case['name']}: changed compressed stream {key}")


def attacks():
    ok = b"<x/>"
    with warnings.catch_warnings():
        warnings.simplefilter("ignore", UserWarning)
        yield "duplicate", make([("a.xml", ok)]*2), 3004
    for path in ["A.xml", "%61.xml", "../a.xml", "%2e%2e/a.xml", "dir\\x", "/absolute", "x%2fa"]:
        # zipfile.ZipInfo rewrites os.sep ('\\' on Windows) to '/' when creating entries.
        # Patch a same-length placeholder so the archive genuinely contains a backslash.
        if "\\" in path:
            raw = make([("a.xml", ok), (path.replace("\\", "\x01"), ok)]).replace(
                path.replace("\\", "\x01").encode(), path.encode()
            )
        else:
            raw = make([("a.xml", ok), (path, ok)])
        yield path, raw, 3004
    yield "ratio", make([("part.bin", b"z"*65536)]), 3005
    for name, xml in [("DTD", b"<!DOCTYPE x><x/>"),
                      ("XXE", b"<!DOCTYPE x [<!ENTITY e SYSTEM 'file:///blocked'>]><x>&e;</x>"),
                      ("invalid", b"<x>\x01</x>"), ("bad UTF-8", b"<a>\xc0\x80</a>")]:
        yield name, make([("part.xml", xml)]), 1002
    yield "depth", make([("part.xml", b"<x>"*50000+b"</x>"*50000)], zipfile.ZIP_STORED), 3005
    data = bytearray(make([("a", b"A"), ("b", b"B")], zipfile.ZIP_STORED))
    cd = data.index(b"PK\x01\x02")
    for offset in (18, 22):
        struct.pack_into("<I", data, offset, 5)
        struct.pack_into("<I", data, cd+offset+2, 5)
    yield "overlap", data, 3004
    good = make([("part.xml", ok)])
    yield "truncated", good[:-1], 3004
    damaged = bytearray(good)
    damaged[38] ^= 1
    yield "damaged stream", damaged, 3004


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--library", type=Path)
    p.add_argument("--write", type=Path, help="materialize deterministic test packages")
    p.add_argument("--actual", type=Path, help="independently saved outputs to compare")
    p.add_argument("--vectors", type=Path, default=HERE/"golden.json")
    args = p.parse_args()
    if args.actual and args.write and args.actual.resolve() == args.write.resolve():
        p.error("inputs and actual outputs must be separate")
    if args.vectors.suffix in (".yaml", ".yml"):
        import yaml
        corpus = yaml.safe_load(args.vectors.read_text(encoding="utf8"))
    else:
        corpus = json.loads(args.vectors.read_text(encoding="utf8"))
    if corpus["format"] != "openxml-parts/1" or not corpus["cases"]:
        raise ValueError("unknown or empty corpus")
    if args.library:
        lib = C.CDLL(str(args.library.resolve()))
        lib.openxml_package_validate.argtypes = [C.c_void_p, C.c_void_p, C.c_uint64]
        env = C.c_void_p()
        if lib.openxml_env_create(None, C.byref(env)):
            raise RuntimeError("environment")
        def validate(data, expected, label):
            actual = lib.openxml_package_validate(env, bytes(data), len(data))
            if actual != expected:
                raise ValueError(f"{label}: expected {expected}, got {actual}")
    try:
        for case in corpus["cases"]:
            name = case["name"]
            if Path(name).name != name or name in ("", ".", ".."):
                raise ValueError("invalid case name")
            data = make_golden(case)
            compare(case, data)
            if args.write:
                args.write.mkdir(parents=True, exist_ok=True)
                (args.write/name).write_bytes(data)
            if args.actual:
                compare(case, (args.actual/name).read_bytes())
            if args.library:
                validate(data, 0, name)
                from leases import roundtrip
                compare(case, roundtrip(lib, env, data))
        print(f"verified {len(corpus['cases'])} golden packages")
        if args.library:
            for i, (label, data, expected) in enumerate(attacks(), 1):
                validate(data, expected, label)
            print(f"rejected {i} malformed packages")
    finally:
        if args.library and lib.openxml_env_destroy(env):
            raise RuntimeError("leaked environment")


if __name__ == "__main__":
    main()
