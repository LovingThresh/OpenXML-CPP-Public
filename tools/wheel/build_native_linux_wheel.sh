#!/usr/bin/env bash
# Build and repair a portable Linux manylinux wheel for the single-boundary
# native Python package (bindings/python/openxml + libopenxml.so + optional
# libopenxml_protocol_c.so).
#
# Intended for manylinux_2_28 containers (x86_64 / aarch64) as well as local
# Linux environments with GCC >= 13, CMake >= 3.25, and Ninja.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"

ARCH="$(uname -m)"
DEFAULT_PLAT="manylinux_2_28_${ARCH}"

PLAT="${DEFAULT_PLAT}"
OUTPUT_DIR="${REPO_ROOT}/dist"
WORK_DIR=""
SKIP_CODEGEN=0
NO_AUDITWHEEL=0
JOBS="${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
PYTHON_BIN="${PYTHON_BIN:-python3}"

usage() {
    cat <<EOF
Usage: $(basename "$0") [options]

Options:
  --plat TAG          Target auditwheel platform tag (default: ${DEFAULT_PLAT})
  --output-dir DIR    Directory for final wheel(s) (default: ${REPO_ROOT}/dist)
  --work-dir DIR      Intermediate build/staging directory (default: temporary dir)
  --python BIN        Python interpreter to invoke (default: ${PYTHON_BIN})
  --jobs N            Max parallel compile jobs (default: ${JOBS})
  --skip-codegen      Do not run tools/codegen even if generated/ is missing
  --no-auditwheel     Skip auditwheel show/repair (useful for local non-manylinux builds)
  -h, --help          Show this help message and exit
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --plat)
            PLAT="$2"
            shift 2
            ;;
        --output-dir)
            OUTPUT_DIR="$2"
            shift 2
            ;;
        --work-dir)
            WORK_DIR="$2"
            shift 2
            ;;
        --python)
            PYTHON_BIN="$2"
            shift 2
            ;;
        --jobs)
            JOBS="$2"
            shift 2
            ;;
        --skip-codegen)
            SKIP_CODEGEN=1
            shift
            ;;
        --no-auditwheel)
            NO_AUDITWHEEL=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "Unknown argument: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

# Auto-enable gcc-toolset-15 / gcc-toolset-14 in manylinux/AlmaLinux/RHEL images
# if GCC isn't already explicitly pinned.
if [[ -z "${CC:-}" && -z "${CXX:-}" ]]; then
    for toolset in /opt/rh/gcc-toolset-15/enable /opt/rh/gcc-toolset-14/enable; do
        if [[ -f "${toolset}" ]]; then
            echo "==> Sourcing ${toolset}"
            # shellcheck disable=SC1090
            source "${toolset}"
            break
        fi
    done
fi

command -v "${PYTHON_BIN}" >/dev/null 2>&1 || { echo "Error: Python not found: ${PYTHON_BIN}" >&2; exit 1; }
command -v cmake >/dev/null 2>&1 || { echo "Error: cmake not found" >&2; exit 1; }
command -v ninja >/dev/null 2>&1 || { echo "Error: ninja not found" >&2; exit 1; }

CC_BIN="${CC:-gcc}"
CXX_BIN="${CXX:-g++}"
command -v "${CC_BIN}" >/dev/null 2>&1 || { echo "Error: C compiler not found: ${CC_BIN}" >&2; exit 1; }
command -v "${CXX_BIN}" >/dev/null 2>&1 || { echo "Error: C++ compiler not found: ${CXX_BIN}" >&2; exit 1; }

GCC_VER="$("${CXX_BIN}" -dumpfullversion -dumpversion 2>/dev/null || echo "0")"
GCC_MAJOR="${GCC_VER%%.*}"
if [[ "${GCC_MAJOR}" -lt 13 ]]; then
    echo "Error: OpenXML-CPP requires GCC >= 13 (found ${CXX_BIN} ${GCC_VER})." >&2
    exit 1
fi

CMAKE_VER="$(cmake --version | head -n1 | awk '{print $3}')"
CMAKE_MAJOR="$(echo "${CMAKE_VER}" | cut -d. -f1)"
CMAKE_MINOR="$(echo "${CMAKE_VER}" | cut -d. -f2)"
if [[ "${CMAKE_MAJOR}" -lt 3 || ( "${CMAKE_MAJOR}" -eq 3 && "${CMAKE_MINOR}" -lt 25 ) ]]; then
    echo "Error: OpenXML-CPP requires CMake >= 3.25 (found ${CMAKE_VER})." >&2
    exit 1
fi

echo "==> Toolchain:"
echo "    Python : $("${PYTHON_BIN}" --version)"
echo "    CMake  : ${CMAKE_VER}"
echo "    Ninja  : $(ninja --version)"
echo "    CC/CXX : ${CC_BIN} / ${CXX_BIN} (${GCC_VER})"
echo "    Target : ${PLAT}"

# Generate typed DOM sources if not already present.
if [[ "${SKIP_CODEGEN}" -eq 0 && ! -d "${REPO_ROOT}/generated/gen_include" ]]; then
    echo "==> Generating OpenXML sources..."
    (cd "${REPO_ROOT}/tools" && "${PYTHON_BIN}" -m codegen --data-dir ../data --output-dir ../generated)
elif [[ ! -d "${REPO_ROOT}/generated/gen_include" ]]; then
    echo "Warning: generated/gen_include is missing and --skip-codegen was set." >&2
fi

"${PYTHON_BIN}" -B "${REPO_ROOT}/tools/idl_compiler.py" --check

CLEAN_WORK=0
if [[ -z "${WORK_DIR}" ]]; then
    WORK_DIR="$(mktemp -d -t openxml-native-wheel-XXXXXX)"
    CLEAN_WORK=1
fi
cleanup() {
    if [[ "${CLEAN_WORK}" -eq 1 && -d "${WORK_DIR}" ]]; then
        rm -rf "${WORK_DIR}"
    fi
}
trap cleanup EXIT

DEPS_DIR="${WORK_DIR}/deps"
PREFIX="${DEPS_DIR}/install"
ENGINE_BUILD="${WORK_DIR}/engine-build"
PKG_STAGE="${WORK_DIR}/pkg-stage"
RAW_DIR="${WORK_DIR}/raw"
REPAIRED_DIR="${WORK_DIR}/repaired"
mkdir -p "${DEPS_DIR}" "${PREFIX}" "${ENGINE_BUILD}" "${RAW_DIR}" "${REPAIRED_DIR}" "${OUTPUT_DIR}"

export CMAKE_BUILD_PARALLEL_LEVEL="${JOBS}"

fetch_source() {
    local name=$1 url=$2 digest=$3 archive="${DEPS_DIR}/${1}.tar"
    if ! echo "${digest}  ${archive}" | sha256sum --check --status - 2>/dev/null; then
        curl --fail --location --retry 3 "${url}" -o "${archive}.part"
        echo "${digest}  ${archive}.part" | sha256sum --check -
        mv "${archive}.part" "${archive}"
    fi
    if [[ ! -f "${DEPS_DIR}/${name}/.extracted" ]]; then
        mkdir -p "${DEPS_DIR}/${name}"
        tar -xf "${archive}" --strip-components=1 -C "${DEPS_DIR}/${name}"
        touch "${DEPS_DIR}/${name}/.extracted"
    fi
}

build_dependency() {
    local name=$1
    shift
    cmake -S "${DEPS_DIR}/${name}" -B "${DEPS_DIR}/${name}-build" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER="${CC_BIN}" \
        -DCMAKE_CXX_COMPILER="${CXX_BIN}" \
        -DBUILD_SHARED_LIBS=OFF \
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
        -DCMAKE_INSTALL_PREFIX="${PREFIX}" \
        "$@"
    cmake --build "${DEPS_DIR}/${name}-build" --target install
}

echo "==> Building static -fPIC dependencies (pugixml, expat, zlib)..."
fetch_source pugixml-1.15 https://github.com/zeux/pugixml/releases/download/v1.15/pugixml-1.15.tar.gz \
    655ade57fa703fb421c2eb9a0113b5064bddb145d415dd1f88c79353d90d511a
build_dependency pugixml-1.15 -DPUGIXML_NO_EXCEPTIONS=ON

fetch_source expat-2.7.3 https://github.com/libexpat/libexpat/releases/download/R_2_7_3/expat-2.7.3.tar.xz \
    71df8f40706a7bb0a80a5367079ea75d91da4f8c65c58ec59bcdfbf7decdab9f
build_dependency expat-2.7.3 -DEXPAT_SHARED_LIBS=OFF -DEXPAT_BUILD_TOOLS=OFF \
    -DEXPAT_BUILD_TESTS=OFF -DEXPAT_BUILD_EXAMPLES=OFF -DEXPAT_BUILD_DOCS=OFF

fetch_source zlib-1.3.1 https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz \
    9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23
build_dependency zlib-1.3.1 -DZLIB_BUILD_EXAMPLES=OFF

echo "==> Building single-boundary native engine and optional protocol library..."
cmake -S "${REPO_ROOT}" -B "${ENGINE_BUILD}" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="${CC_BIN}" \
    -DCMAKE_CXX_COMPILER="${CXX_BIN}" \
    -DCMAKE_PREFIX_PATH="${PREFIX}" \
    -DZLIB_USE_STATIC_LIBS=ON \
    -DEXPAT_USE_STATIC_LIBS=ON \
    -DOPENXML_SINGLE_BOUNDARY=ON \
    -DOPENXML_BUILD_SHARED=ON \
    -DOPENXML_BUILD_PROTOCOL=ON \
    -DOPENXML_PYTHON_WHEEL=ON \
    -DOPENXML_UNITY_BUILD=ON \
    -DOPENXML_BUILD_TESTS=OFF
cmake --build "${ENGINE_BUILD}" --target openxml openxml_protocol_c

echo "==> Staging bindings/python with bundled shared libraries..."
rm -rf "${PKG_STAGE}"
mkdir -p "${PKG_STAGE}"
cp -a "${REPO_ROOT}/bindings/python/." "${PKG_STAGE}/"
rm -rf "${PKG_STAGE}/tests" "${PKG_STAGE}/build" "${PKG_STAGE}/.pytest_cache" "${PKG_STAGE}"/*.egg-info
find "${PKG_STAGE}" -name '__pycache__' -type d -exec rm -rf {} +
mkdir -p "${PKG_STAGE}/openxml/_native"
cp -f "${ENGINE_BUILD}/engine/libopenxml.so" "${PKG_STAGE}/openxml/_native/libopenxml.so"
cp -f "${ENGINE_BUILD}/engine/libopenxml_protocol_c.so" "${PKG_STAGE}/openxml/_native/libopenxml_protocol_c.so"
cp -f "${REPO_ROOT}/LICENSE" "${PKG_STAGE}/LICENSE"
cp -f "${REPO_ROOT}/LICENSE-AGPL-3.0" "${PKG_STAGE}/LICENSE-AGPL-3.0"
cp -f "${REPO_ROOT}/THIRD_PARTY_NOTICES.md" "${PKG_STAGE}/THIRD_PARTY_NOTICES.md"

echo "==> Building wheel from staged package..."
"${PYTHON_BIN}" -m pip wheel --no-deps --no-build-isolation --wheel-dir "${RAW_DIR}" "${PKG_STAGE}"

mapfile -t RAW_WHEELS < <(find "${RAW_DIR}" -maxdepth 1 -name '*.whl' | sort)
if [[ "${#RAW_WHEELS[@]}" -ne 1 ]]; then
    echo "Error: expected exactly 1 built wheel, found ${#RAW_WHEELS[@]}: ${RAW_WHEELS[*]}" >&2
    exit 1
fi
RAW_WHEEL="${RAW_WHEELS[0]}"
echo "==> Raw wheel: ${RAW_WHEEL}"

# Retag from py3-none-any to py3-none-linux_<arch> with Root-Is-Purelib: false
# and regenerated RECORD hashes before auditwheel verification/repair.
RETAG_DIR="${WORK_DIR}/retagged"
mkdir -p "${RETAG_DIR}"
RETAGGED_WHEEL="$("${PYTHON_BIN}" - "${RAW_WHEEL}" "${RETAG_DIR}" "py3-none-linux_${ARCH}" <<'PY'
import base64
import csv
import hashlib
import io
import sys
import zipfile
from pathlib import Path

src = Path(sys.argv[1])
out_dir = Path(sys.argv[2])
new_tag = sys.argv[3]

parts = src.stem.split("-")
dist_ver = "-".join(parts[:2])
dst = out_dir / f"{dist_ver}-{new_tag}.whl"

with zipfile.ZipFile(src, "r") as zin, zipfile.ZipFile(dst, "w", compression=zipfile.ZIP_DEFLATED) as zout:
    record_name = None
    rows = []
    for info in zin.infolist():
        if info.filename.endswith(".dist-info/RECORD"):
            record_name = info.filename
            continue
        data = zin.read(info.filename)
        if info.filename.endswith(".dist-info/WHEEL"):
            lines = []
            for line in data.decode("utf-8").splitlines():
                if line.startswith("Root-Is-Purelib:"):
                    lines.append("Root-Is-Purelib: false")
                elif line.startswith("Tag:"):
                    lines.append(f"Tag: {new_tag}")
                else:
                    lines.append(line)
            data = ("\n".join(lines) + "\n").encode("utf-8")
        zout.writestr(info, data)
        digest = base64.urlsafe_b64encode(hashlib.sha256(data).digest()).rstrip(b"=").decode("ascii")
        rows.append((info.filename, f"sha256={digest}", str(len(data))))
    if record_name is None:
        raise SystemExit("Error: wheel is missing .dist-info/RECORD")
    buf = io.StringIO()
    writer = csv.writer(buf, lineterminator="\n")
    writer.writerows(rows)
    writer.writerow((record_name, "", ""))
    zout.writestr(record_name, buf.getvalue().encode("utf-8"))

print(dst)
PY
)"
echo "==> Retagged wheel: ${RETAGGED_WHEEL}"

if [[ "${NO_AUDITWHEEL}" -eq 0 ]]; then
    command -v auditwheel >/dev/null 2>&1 || "${PYTHON_BIN}" -m pip install --upgrade auditwheel
    echo "==> auditwheel show:"
    auditwheel show "${RETAGGED_WHEEL}" || true
    echo "==> Repairing wheel for ${PLAT} (excluding sibling libopenxml.so)..."
    auditwheel repair "${RETAGGED_WHEEL}" --plat "${PLAT}" --exclude libopenxml.so --wheel-dir "${REPAIRED_DIR}"
    mapfile -t REPAIRED_WHEELS < <(find "${REPAIRED_DIR}" -maxdepth 1 -name '*.whl' | sort)
    if [[ "${#REPAIRED_WHEELS[@]}" -ne 1 ]]; then
        echo "Error: expected exactly 1 repaired wheel in ${REPAIRED_DIR}, found ${#REPAIRED_WHEELS[@]}: ${REPAIRED_WHEELS[*]}" >&2
        exit 1
    fi
    cp -f "${REPAIRED_WHEELS[0]}" "${OUTPUT_DIR}/"
    FINAL_WHEEL="${OUTPUT_DIR}/$(basename "${REPAIRED_WHEELS[0]}")"
else
    cp -f "${RETAGGED_WHEEL}" "${OUTPUT_DIR}/"
    FINAL_WHEEL="${OUTPUT_DIR}/$(basename "${RETAGGED_WHEEL}")"
    echo "==> Skipping auditwheel (--no-auditwheel); copied to ${FINAL_WHEEL}"
fi

echo "==> Final wheel contents (openxml/_native):"
"${PYTHON_BIN}" - "${FINAL_WHEEL}" <<'PY'
import hashlib
import sys
import zipfile
from pathlib import Path

whl = Path(sys.argv[1])
sha = hashlib.sha256(whl.read_bytes()).hexdigest()
with zipfile.ZipFile(whl) as zf:
    native = [i for i in zf.infolist() if "_native/" in i.filename or ".libs/" in i.filename]
    print(f"Wheel: {whl} ({whl.stat().st_size:,} bytes, SHA-256 {sha}, {len(zf.infolist())} total entries)")
    for info in sorted(native, key=lambda i: i.filename):
        print(f"  {info.filename}  ({info.file_size:,} bytes)")
    names = [Path(i.filename).name for i in native]
    for req in ("libopenxml.so", "libopenxml_protocol_c.so"):
        if req not in names:
            raise SystemExit(f"Error: missing openxml/_native/{req} in wheel!")
    dups = [n for n in names if n.startswith(("libopenxml.so.", "libopenxml_protocol_c.so.", "libopenxml_agent.so"))]
    if dups:
        raise SystemExit(f"Error: unexpected duplicate or legacy libraries in wheel: {dups}")
PY

echo "==> Done: ${FINAL_WHEEL}"
