#!/usr/bin/env bash
# link.sh: makes out/sable-llvm.so, .dylib or .dll of the static libraries in
# out/llvm/ (an archive of LLVM's, or what build-llvm.sh made), zlib and zstd
# (compression.sh) and shim.cpp. Only exports.txt's names and the shim's are
# seen from outside.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); X=$here/out/llvm; Z=$here/out/compression
kept='AArch64|WebAssembly|X86'
cd "$here/out"

# Empty initialisers for the other backends: lld's linkers name every one the
# archive was built with, which would link them all.
others=$(sed -n 's/^LLVM_TARGET(\(.*\))$/\1/p' "$X/include/llvm/Config/Targets.def" | tr -d '\r' | grep -vxE "$kept" || true)
{
    echo 'typedef int no_backend;'
    for t in $others; do
        for part in TargetInfo Target TargetMC AsmPrinter AsmParser; do echo "void LLVMInitialize$t$part(void) {}"; done
    done
} > backends.c

# Every library of LLVM's and lld's but those backends' and what is no part of it.
libraries() {
    local left='LLVM-C|LLVMExegesis[A-Za-z0-9]*|lldMinGW'
    [ -z "$others" ] || left="$left|LLVM($(echo $others | tr ' ' '|'))(Asm|Code|Desc|Dis|Info|Target|Utils)[A-Za-z0-9]*"
    ls "$X"/lib/*LLVM*"$1" "$X"/lib/*lld*"$1" | grep -vE "/(lib)?($left)\\$1\$"
}

defines='-DNDEBUG -D__STDC_CONSTANT_MACROS -D__STDC_FORMAT_MACROS -D__STDC_LIMIT_MACROS'
unix() {
    cxx="${CXX:-clang++} -O2 -fPIC -fvisibility=hidden -fvisibility-inlines-hidden -ffunction-sections -fdata-sections"
    $cxx -std=c++17 -fno-exceptions -fno-rtti -w $defines "$@" -I"$X/include" -c ../shim.cpp -o shim.o
    ${CC:-clang} -O2 -fPIC -w -c ../stubs.c -o stubs.o
    ${CC:-clang} -O2 -fPIC -w -c backends.c -o backends.o
}

# shellcheck disable=SC2046,SC2086
case $(uname -s) in
Linux)
    unix -D_GNU_SOURCE
    { echo '{ global: SableLlvm*;'; sed 's/$/;/' ../exports.txt; echo 'local: *; };'; } > exports.map
    sed 's/^/-Wl,-u,/' ../exports.txt > undefined.rsp
    $cxx -fuse-ld=lld -shared -o sable-llvm.so -Wl,-soname,sable-llvm.so shim.o stubs.o backends.o @undefined.rsp \
        -Wl,--start-group $(libraries .a) "$Z/lib/libz.a" "$Z/lib/libzstd.a" -Wl,--end-group -static-libstdc++ -static-libgcc \
        -Wl,--version-script,exports.map -Wl,--gc-sections -Wl,--icf=safe -Wl,-z,defs -Wl,-s -lpthread -ldl -lrt -lm
    ;;
Darwin)
    unix
    { echo '_SableLlvm*'; sed 's/^/_/' ../exports.txt; } > exports.list
    sed 's/^/-Wl,-u,_/' ../exports.txt > undefined.rsp
    $cxx -dynamiclib -o sable-llvm.dylib -install_name @rpath/sable-llvm.dylib shim.o stubs.o backends.o @undefined.rsp \
        $(libraries .a) "$Z/lib/libz.a" "$Z/lib/libzstd.a" -Wl,-exported_symbols_list,exports.list -Wl,-dead_strip -Wl,-x
    ;;
*)
    export MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
    include=$(cygpath -m "$X/include")
    clang-cl -nologo -c -MT -O2 -std:c++17 -GR- -EHs-c- -DUNICODE -D_UNICODE -D_CRT_SECURE_NO_WARNINGS $defines -w "-I$include" ../shim.cpp -Foshim.obj
    clang-cl -nologo -c -MT -O2 -w ../stubs.c -Fostubs.obj
    clang-cl -nologo -c -MT -O2 -w backends.c -Fobackends.obj
    { echo EXPORTS; sed 's/^/  /' ../exports.txt; } > sable-llvm.def
    { libraries .lib; echo "$Z/lib/zlib.lib"; echo "$Z/lib/zstd.lib"; } | cygpath -m -f - > libraries.rsp
    lld-link -nologo -dll -out:sable-llvm.dll -noimplib -def:sable-llvm.def shim.obj stubs.obj backends.obj @libraries.rsp \
        -include:malloc -opt:ref -opt:icf -delayload:shell32.dll -delayload:ole32.dll delayimp.lib \
        psapi.lib shell32.lib ole32.lib uuid.lib advapi32.lib ws2_32.lib ntdll.lib version.lib
    ;;
esac
ls -l sable-llvm.*
