#!/usr/bin/env bash
# compression.sh: makes zlib and zstd from their source as static libraries,
# in out/compression/ with their headers: an object to link may have
# compressed debug sections.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$here/out"; cd "$here/out"
[ -d zlib ] || "$here/fetch.sh" source-zlib zlib
[ -d zstd ] || "$here/fetch.sh" source-zstd zstd
rm -rf compression; mkdir -p compression/{include,lib,objects}
cp zlib/zlib.h zlib/zconf.h zstd/lib/zstd.h zstd/lib/zstd_errors.h zstd/lib/zdict.h compression/include/
zlib=$(ls zlib/*.c | grep -v '/gz')
zstd=$(ls zstd/lib/{common,compress,decompress}/*.c)
for part in zlib zstd; do
    objects=()
    for source in ${!part}; do
        object=compression/objects/$part-$(basename "$source" .c).o
        case $(uname -s) in
        Linux | Darwin) ${CC:-clang} -O2 -fPIC -fvisibility=hidden -w -DZSTD_DISABLE_ASM -DZSTD_LEGACY_SUPPORT=0 -c "$source" -o "$object" ;;
        *) MSYS_NO_PATHCONV=1 clang-cl -nologo -c -MT -O2 -w -DZSTD_DISABLE_ASM -DZSTD_LEGACY_SUPPORT=0 "$source" "-Fo$object" ;;
        esac
        objects+=("$object")
    done
    case $(uname -s) in
    Linux | Darwin) ar rcs "compression/lib/lib${part/zlib/z}.a" "${objects[@]}" ;;
    *) MSYS_NO_PATHCONV=1 llvm-lib -nologo "-out:compression/lib/$part.lib" "${objects[@]}" ;;
    esac
done
ls -l compression/lib
