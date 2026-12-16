#!/usr/bin/env bash
# build-llvm.sh: builds LLVM's and lld's static libraries from LLVM's source as
# it is released, into out/llvm/, for a host LLVM has no usable archive for
# (macOS). Three backends, no clang, no tools. Run compression.sh first.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); cd "$here/out"
[ -d source ] || "$here/fetch.sh" source-llvm source
z=$here/out/compression
cmake -G Ninja -S source/llvm -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$here/out/llvm" \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-}" -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_CXX_VISIBILITY_PRESET=hidden \
    -DLLVM_ENABLE_PROJECTS=lld '-DLLVM_TARGETS_TO_BUILD=X86;AArch64;WebAssembly' -DLLVM_ENABLE_ASSERTIONS=OFF \
    -DLLVM_BUILD_TOOLS=OFF -DLLVM_BUILD_UTILS=OFF -DLLD_BUILD_TOOLS=OFF -DLLVM_BUILD_LLVM_C_DYLIB=OFF \
    -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF \
    -DLLVM_ENABLE_LIBXML2=OFF -DLLVM_ENABLE_LIBEDIT=OFF -DLLVM_ENABLE_LIBPFM=OFF -DLLVM_ENABLE_BINDINGS=OFF \
    -DLLVM_ENABLE_ZLIB=FORCE_ON -DZLIB_INCLUDE_DIR="$z/include" -DZLIB_LIBRARY="$z/lib/libz.a" \
    -DLLVM_ENABLE_ZSTD=FORCE_ON -DLLVM_USE_STATIC_ZSTD=ON -Dzstd_INCLUDE_DIR="$z/include" -Dzstd_LIBRARY="$z/lib/libzstd.a" -Dzstd_STATIC_LIBRARY="$z/lib/libzstd.a"
ninja -C build
ninja -C build install > /dev/null
