#!/usr/bin/env bash
# fetch.sh <name> <directory>: downloads what pins.txt has under the name,
# checks its SHA-256 and unpacks it into the directory, which must not exist.
# Of an archive of LLVM's only the headers and the static libraries are kept.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); name=$1; to=$2
[ ! -e "$to" ] || { echo "$to exists already" >&2; exit 1; }
read -r _ sum url < <(grep "^$name " "$here/pins.txt" | tr -d '\r')
file=$(mktemp -d)/${url##*/}
curl -fsSL --retry 5 --retry-all-errors -o "$file" "$url"
if command -v sha256sum > /dev/null; then got=$(sha256sum "$file"); else got=$(shasum -a 256 "$file"); fi
got=${got#\\}; got=${got%% *}
[ "$got" = "$sum" ] || { echo "$url has the SHA-256 $got, and pins.txt says $sum" >&2; exit 1; }
mkdir -p "$to"
case $name in
archive-*)
    zstd -dc --long=31 "$file" | tar -x -C "$to" --strip-components=1 --wildcards '*/include/*' '*/lib/*LLVM*.a' '*/lib/liblld*.a' '*/lib/LLVM*.lib' '*/lib/lld*.lib' 2> "$file.log" || {
        # tar fails for a pattern that nothing matches: one system's names are never in the other's archive.
        grep -v 'Not found in archive\|Exiting with failure status' "$file.log" >&2 && exit 1
        true
    } ;;
# zstd's tests have symbolic links, which Windows' tar can't make.
source-zstd) tar -xf "$file" -C "$to" --strip-components=1 --exclude='*/tests/*' ;;
*) tar -xf "$file" -C "$to" --strip-components=1 ;;
esac
rm -f "$file"
