#!/usr/bin/env bash
# Build a single-boundary kernel, run its consumers and record the linked image.
set -euo pipefail
cd "$(dirname "$0")/.."
arch=${1:-wasm32}
profile=${2:-full}
case "$arch/$profile" in
    wasm32/full|wasm32/word|aarch64/full|loongarch64/full) ;;
    *) echo "Usage: $0 {wasm32 [full|word]|aarch64|loongarch64}" >&2; exit 2 ;;
esac

export CMAKE_BUILD_PARALLEL_LEVEL=${CMAKE_BUILD_PARALLEL_LEVEL:-4}
build="$PWD/build-$arch-$profile"
work="$PWD/build/cross/$arch"
prefix="$work/install"
mkdir -p "$work"
configure=(cmake)
toolchain=()
options=()
targets=(openxml abi_layout abi_commands kernel_tests)
tests='abi_layout|abi_commands|kernel_tests'
domains=(word sheet deck)
if [[ $arch == wasm32 ]]; then
    # Keep a local SDK under the ignored build directory for Linux and WSL.
    if ! command -v emcmake >/dev/null; then
        sdk="$work/emsdk"
        if [[ ! -x "$sdk/emsdk" ]]; then
            git clone --depth 1 --branch 3.1.74 https://github.com/emscripten-core/emsdk.git "$sdk"
        fi
        "$sdk/emsdk" install 3.1.74
        "$sdk/emsdk" activate 3.1.74
        source "$sdk/emsdk_env.sh"
    fi
    if [[ -n ${EMSDK_NODE:-} ]]; then
        export PATH="$(dirname "$EMSDK_NODE"):$PATH"
    fi
    emcc --version
    node --version
    configure=(emcmake cmake)
    options=(-DOPENXML_BUILD_SHARED=OFF -DOPENXML_UNITY_BUILD=OFF -DOPENXML_SCHEMA_PCH=ON)
    targets+=(openxml_wasm abi_word_fields)
    tests+='|wasm_module|abi_word_fields'
    target=wasm32-emscripten
    library="$build/engine/openxml.wasm"
    if [[ $profile == word ]]; then
        domains=(word)
        target+=-word-only
        targets+=(openxml_word_wasi abi_live_session_c abi_word_regressions)
        tests+='|abi_live_session_c|abi_word_regressions'
    fi
else
    triple="$arch-linux-gnu"
    sysroot=${CROSS_SYSROOT:-/usr/$triple}
    toolchain=(-DCMAKE_SYSTEM_NAME=Linux "-DCMAKE_SYSTEM_PROCESSOR=$arch"
        "-DCMAKE_C_COMPILER=$triple-gcc" "-DCMAKE_CXX_COMPILER=$triple-g++"
        "-DCMAKE_CROSSCOMPILING_EMULATOR=qemu-$arch;-L;$sysroot"
        -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY
        -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY)
    options=(-DOPENXML_BUILD_SHARED=ON -DOPENXML_UNITY_BUILD=ON -DZLIB_USE_STATIC_LIBS=ON)
    target="linux-${arch/aarch64/arm64}-cross"
    library="$build/engine/libopenxml.so"
fi

# Never resolve XML or ZIP dependencies against host libraries.
fetch_source() {
    local name=$1 url=$2 digest=$3 archive="$work/$1.tar"
    if ! echo "$digest  $archive" | sha256sum --check --status - 2>/dev/null; then
        curl --fail --location --retry 3 "$url" -o "$archive.part"
        echo "$digest  $archive.part" | sha256sum --check -
        mv "$archive.part" "$archive"
    fi
    if [[ ! -f $work/$name/.extracted ]]; then
        mkdir -p "$work/$name"
        tar -xf "$archive" --strip-components=1 -C "$work/$name"
        touch "$work/$name/.extracted"
    fi
}
build_dependency() {
    local name=$1
    shift
    "${configure[@]}" -S "$work/$name" -B "$work/$name-build" -G Ninja "${toolchain[@]}" \
        -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
        "-DCMAKE_INSTALL_PREFIX=$prefix" "$@"
    cmake --build "$work/$name-build" --target install
}

fetch_source pugixml-1.15 https://github.com/zeux/pugixml/releases/download/v1.15/pugixml-1.15.tar.gz \
    655ade57fa703fb421c2eb9a0113b5064bddb145d415dd1f88c79353d90d511a
build_dependency pugixml-1.15 -DPUGIXML_NO_EXCEPTIONS=ON
fetch_source expat-2.7.3 https://github.com/libexpat/libexpat/releases/download/R_2_7_3/expat-2.7.3.tar.xz \
    71df8f40706a7bb0a80a5367079ea75d91da4f8c65c58ec59bcdfbf7decdab9f
build_dependency expat-2.7.3 -DEXPAT_SHARED_LIBS=OFF -DEXPAT_BUILD_TOOLS=OFF \
    -DEXPAT_BUILD_TESTS=OFF -DEXPAT_BUILD_EXAMPLES=OFF -DEXPAT_BUILD_DOCS=OFF
if [[ $arch == wasm32 ]]; then
    fetch_source fast_float-8.0.2 https://github.com/fastfloat/fast_float/archive/refs/tags/v8.0.2.tar.gz \
        e14a33089712b681d74d94e2a11362643bd7d769ae8f7e7caefe955f57f7eacd
    options+=("-DFAST_FLOAT_INCLUDE_DIR=$work/fast_float-8.0.2/include")
    embuilder build zlib
else
    fetch_source zlib-1.3.1 https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz \
        9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23
    build_dependency zlib-1.3.1 -DZLIB_BUILD_EXAMPLES=OFF
fi

(cd tools && python3 -m codegen --data-dir ../data --output-dir ../generated)
python3 -B tools/idl_compiler.py --check
other=ON
if [[ $profile == word ]]; then other=OFF; fi
"${configure[@]}" -G Ninja -S . -B "$build" "${toolchain[@]}" "${options[@]}" \
    "-DCMAKE_FIND_ROOT_PATH=$prefix" -DCMAKE_BUILD_TYPE=Release \
    -DOPENXML_SINGLE_BOUNDARY=ON -DOPENXML_BUILD_TESTS=ON -DOPENXML_BUILD_PROTOCOL=ON \
    -DOPENXML_ENABLE_WORD=ON "-DOPENXML_ENABLE_SHEET=$other" "-DOPENXML_ENABLE_DECK=$other"
cmake --build "$build" --target "${targets[@]}"
if [[ $arch == wasm32 ]]; then
    python3 -B tools/audit_schema.py --build "$build" --nm emnm --domains "${domains[@]}" \
        --output "$build/size/symbol-graph-$target.json"
    if [[ $profile == word ]]; then
        python3 -B tools/audit_boundary.py --build "$build" --library "$build/engine/openxml_word_wasi.wasm"
    fi
fi
python3 -B tools/audit_boundary.py --build "$build" --library "$library"
python3 -B tools/track_size.py --library "$library" --target "$target" \
    --output "$build/size/$target.json"
ctest --test-dir "$build" -R "^($tests)$" --output-on-failure --no-tests=error --output-junit regression.xml
