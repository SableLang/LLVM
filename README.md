# LLVM for Sable

LLVM as the one library [Sable](https://github.com/Rikarin/Sable)'s compiler
loads: `sable-llvm.so`, `.dylib` or `.dll`. It has

- LLVM's C API, without its JIT and disassembler (`exports.txt`),
- the X86, AArch64 and WebAssembly backends,
- lld's four linkers, for ELF, Mach-O, COFF and WebAssembly,
- `shim.cpp`, six functions for what the C API lacks: a target machine with
  a section a function, one with the rest of what clang tells its own
  (constructors in `.init_array`, address significance, the debugger), a
  function's debug information that names what it forwards to, ThinLTO's
  bitcode, its link, and lld.

LLVM itself is not changed: this is no fork.

| Host | Made from |
|---|---|
| linux-x64, linux-arm64, win-x64 | the static libraries in LLVM's own release |
| osx-arm64 | LLVM's source as released, built here, since LLVM's releases often have no macOS archive |

## The files

| | |
|---|---|
| `pins.txt` | the version, and the address and SHA-256 of all that is downloaded |
| `fetch.sh` | downloads one of them, checks it, unpacks it |
| `compression.sh` | zlib and zstd, from source |
| `build-llvm.sh` | LLVM's and lld's static libraries from source (macOS) |
| `link.sh` | the library |
| `check.c` | loads it, compiles and links for every target, calls the result |
| `package.sh` | the `.tar.xz`, with the licences |

## By hand

```bash
./compression.sh
./fetch.sh archive-linux-x64 out/llvm    # on macOS: ./build-llvm.sh
./link.sh
clang -o out/check.exe check.c -ldl && ./out/check.exe out/sable-llvm.so 23.1.5
```

It needs clang, lld, zstd and curl; on Windows, Git Bash and Visual Studio's
C++ libraries too; on macOS, CMake and Ninja.

## A new version

1. The newest release of LLVM that has the archives for Linux and Windows.
2. Its version, addresses and checksums in `pins.txt` (GitHub shows a
   release's SHA-256 beside each file).
3. The workflow passes on all four hosts. `exports.txt` may name what a new
   major version no longer has; the link or the check says which.
4. A tag `v<version>-<number>`, as `v23.1.5-1`, makes the release.

## Licences

`licenses/` has those of what is in the library: LLVM and lld (Apache 2.0 with
LLVM's exceptions), zlib and zstd. Each package has them too.
