#!/usr/bin/env bash
# package.sh <host>: packs the library with the licences of what is in it,
# as out/sable-llvm-<version>-<host>.tar.xz.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); cd "$here"
name=sable-llvm-$(sed -n 's/^llvm //p' pins.txt | tr -d '\r')-$1
rm -rf "out/$name"; mkdir -p "out/$name/licenses"
for library in out/sable-llvm.{so,dylib,dll}; do [ ! -f "$library" ] || cp "$library" "out/$name/"; done
cp licenses/* "out/$name/licenses/"
tar -C out -cf - "$name" | xz -9 -T0 > "out/$name.tar.xz"
ls -l "out/$name" "out/$name.tar.xz"
