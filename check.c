/* check.c <library> <version>: whether a sable-llvm works on this host. It has
   every name of exports.txt; it optimises a function and makes objects of it
   for every target Sable has; its linkers link them, with ThinLTO and with
   compressed debug sections too; a link that fails leaves the next one be; a
   target machine is told what clang tells its own; a function's debug
   information names what it forwards to; what it made for this host is loaded
   and called; and lld's fatal errors are said and leave the process running.
   Run in the repository. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#define open_library(path) ((void *)LoadLibraryA(path))
#define symbol(library, name) ((void *)GetProcAddress((HMODULE)(library), name))
#define why() "LoadLibrary failed"
#else
#include <dlfcn.h>
#define open_library(path) dlopen(path, RTLD_NOW | RTLD_LOCAL)
#define symbol(library, name) dlsym(library, name)
#define why() dlerror()
#endif

static void *llvm;

#define need(condition, ...) do { if (!(condition)) { printf("FAILED: " __VA_ARGS__); printf("\n"); exit(1); } } while (0)

static void *f(const char *name) {
    void *p = symbol(llvm, name);
    need(p, "no %s in the library", name);
    return p;
}

#define CALL(type, name, ...) ((type)f(name))(__VA_ARGS__)
typedef void *(*P0)(void);
typedef void *(*P1)(void *);
typedef void (*V0)(void);
typedef void (*V2)(void *, const void *);

static void *parse(const char *triple, void *machine, const char *more) {
    char text[2048], *error = 0;
    void *module = 0, *buffer;
    snprintf(text, sizeof text,
             "source_filename = \"answer\"\ntarget triple = \"%s\"\n%s\n"
             "define i32 @times(i32 %%x) {\n  %%y = mul i32 %%x, 42\n  ret i32 %%y\n}\n"
             "define i32 @answer(i32 %%x) {\n  %%y = call i32 @times(i32 %%x)\n  ret i32 %%y\n}\n", triple, more);
    buffer = CALL(void *(*)(const char *, size_t, const char *), "LLVMCreateMemoryBufferWithMemoryRangeCopy", text, strlen(text), "answer");
    need(!CALL(int (*)(void *, void *, void **, char **), "LLVMParseIRInContext", CALL(P0, "LLVMContextCreate"), buffer, &module, &error),
         "%s: the IR is not read: %s", triple, error);
    CALL(V2, "LLVMSetModuleDataLayout", module, CALL(P1, "LLVMCreateTargetDataLayout", machine));
    return module;
}

static void *machine_for(const char *triple) {
    char *error = 0;
    void *machine = CALL(void *(*)(const char *, const char *, const char *, int, int, int, char **), "SableLlvmTargetMachine",
                         triple, "", "", 2, 1, 1, &error);
    need(machine, "%s: no target machine: %s", triple, error);
    return machine;
}

static void object(const char *triple, const char *path, const char *more) {
    char *error = 0;
    void *machine = machine_for(triple), *module = parse(triple, machine, more);
    void *failed = CALL(void *(*)(void *, const char *, void *, void *), "LLVMRunPasses", module, "default<O2>", machine,
                        CALL(P0, "LLVMCreatePassBuilderOptions"));
    need(!failed, "%s: the passes: %s", triple, CALL(char *(*)(void *), "LLVMGetErrorMessage", failed));
    need(!CALL(int (*)(void *, void *, const char *, int, char **), "LLVMTargetMachineEmitToFile", machine, module, path, 1, &error),
         "%s: no object: %s", triple, error);
}

/* The command line is split at spaces; none of the paths has one. */
static int link_with(const char *line, char **output) {
    static char held[4096];
    const char *arguments[64];
    int count = 0, again = 0, code;
    snprintf(held, sizeof held, "%s", line);
    for (char *word = strtok(held, " "); word && count < 64; word = strtok(0, " ")) arguments[count++] = word;
    code = CALL(int (*)(const char *const *, int, int *, char **), "SableLlvmLink", arguments, count, &again, output);
    need(again, "lld says it can't be called again after: %s\n%s", line, *output);
    return code;
}

static long size_of(const char *path) {
    FILE *file = fopen(path, "rb");
    long size;
    if (!file) return -1;
    fseek(file, 0, SEEK_END);
    size = ftell(file);
    fclose(file);
    return size;
}

static void links(const char *line, const char *made) {
    char *output = 0;
    int code;
    remove(made);
    code = link_with(line, &output);
    need(code == 0 && size_of(made) > 0, "exit %d of: %s\n%s", code, line, output);
    printf("linked %s, %ld bytes\n", made, size_of(made));
}

static int holds(const char *path, const char *text) {
    size_t length = strlen(text), size = (size_t)size_of(path), found = 0;
    char *bytes = malloc(size);
    FILE *file = fopen(path, "rb");
    need(file && bytes && fread(bytes, 1, size, file) == size, "%s is not read", path);
    fclose(file);
    for (size_t i = 0; !found && i + length <= size; i++) found = !memcmp(bytes + i, text, length);
    free(bytes);
    return (int)found;
}

/* An ELF object made by the machine with clang's options (a section a function
   and a datum, .init_array, address significance, position-independent) has a
   constructor where the C library runs it, and the sections; one made without
   the options has none of them. */
static void options(void) {
    static const char *const more = "@llvm.global_ctors = appending global [1 x {i32, ptr, ptr}] [{i32, ptr, ptr} {i32 65535, ptr @start, ptr null}]\n"
                                    "@datum = global i32 7\ndefine void @start() {\n  store i32 8, ptr @datum\n  ret void\n}\n";
    const char *triple = "x86_64-unknown-linux-gnu", *paths[] = {"out/plain.o", "out/options.o"};
    for (int i = 0; i < 2; i++) {
        char *error = 0;
        void *machine = CALL(void *(*)(const char *, const char *, const char *, int, int, int, const char *, char **), "SableLlvmTargetMachine2",
                             triple, "", "", 2, i ? 1 | 2 | 4 | 8 | 16 : 16, 2, "", &error);
        need(machine, "no target machine with options: %s", error);
        need(!CALL(int (*)(void *, void *, const char *, int, char **), "LLVMTargetMachineEmitToFile", machine, parse(triple, machine, more), paths[i], 1, &error),
             "no object with options: %s", error);
        need(holds(paths[i], ".init_array") == i && holds(paths[i], ".ctors") == !i, "%s has its constructor in the wrong section", paths[i]);
        need(holds(paths[i], ".text.answer") == i, "%s: a section a function", paths[i]);
        need(holds(paths[i], ".data.datum") == i, "%s: a section a datum", paths[i]);
        need(holds(paths[i], ".llvm_addrsig") == i, "%s: address significance", paths[i]);
    }
    printf("a target machine takes its options\n");
}

/* 'answer' as a trampoline to 'times'. */
static void trampoline(void) {
    const char *triple = "x86_64-unknown-linux-gnu", *text;
    void *module = parse(triple, machine_for(triple), "");
    void *builder = CALL(P1, "LLVMCreateDIBuilder", module);
    void *file = CALL(void *(*)(void *, const char *, size_t, const char *, size_t), "LLVMDIBuilderCreateFile", builder, "a.c", 3, "/", 1);
    CALL(void *(*)(void *, int, void *, const char *, size_t, int, const char *, size_t, unsigned, const char *, size_t, int, unsigned, int, int,
                   const char *, size_t, const char *, size_t),
         "LLVMDIBuilderCreateCompileUnit", builder, 1, file, "check", 5, 0, "", 0, 0, "", 0, 1, 0, 0, 0, "", 0, "", 0);
    void *type = CALL(void *(*)(void *, void *, void **, unsigned, int), "LLVMDIBuilderCreateSubroutineType", builder, file, 0, 0, 0);
    void *made = CALL(void *(*)(void *, void *, const char *, size_t, const char *, size_t, void *, unsigned, void *, int, int, unsigned, int, int,
                                const char *, size_t),
                      "SableLlvmDIBuilderCreateTrampoline", builder, file, "answer", 6, "answer", 6, file, 1, type, 0, 1, 1, 0, 0, "times", 5);
    need(made, "no trampoline");
    CALL(V2, "LLVMSetSubprogram", CALL(void *(*)(void *, const char *), "LLVMGetNamedFunction", module, "answer"), made);
    CALL(void (*)(void *), "LLVMDIBuilderFinalize", builder);
    text = CALL(char *(*)(void *), "LLVMPrintModuleToString", module);
    need(strstr(text, "targetFuncName: \"times\""), "a trampoline's target is not in:\n%s", text);
    printf("a trampoline names its target\n");
}

/* Fatal to lld: a program with nowhere to start, whose subsystem it can't
   tell. It says so and returns; whether it can be called again is its own. */
static void fatal_error(void) {
    const char *arguments[] = {"lld-link", "/nologo", "/out:out/none.exe", "out/coff-x64.o"};
    char *output = 0;
    int again = 1, code = CALL(int (*)(const char *const *, int, int *, char **), "SableLlvmLink", arguments, 4, &again, &output);
    need(code != 0 && output && strstr(output, "error"), "exit %d of a link that can't be done, which says: %s", code, output);
    printf("a fatal error is said (again: %d): %s\n", again, output);
}

static void call(const char *made) {
    void *library = open_library(made);
    need(library, "what was linked is not loaded: %s", why());
    int (*answer)(int) = (int (*)(int))symbol(library, "answer");
    need(answer && answer(2) == 84, "what was linked gives a wrong answer");
    printf("called %s\n", made);
}

int main(int count, char **arguments) {
    static const char *const parts[] = {"TargetInfo", "Target", "TargetMC", "AsmPrinter", "AsmParser"};
    static const char *const backends[] = {"X86", "AArch64", "WebAssembly"};
    char name[256], version[64], *error = 0, *output = 0;
    unsigned major, minor, patch;
    int names = 0;
    FILE *exports;

    need(count == 3, "check <library> <version>");
    llvm = open_library(arguments[1]);
    need(llvm, "%s is not loaded: %s", arguments[1], why());
    exports = fopen("exports.txt", "r");
    need(exports, "no exports.txt here");
    while (fscanf(exports, "%255s", name) == 1) { f(name); names++; }
    fclose(exports);
    need(names > 1000, "only %d names in exports.txt", names);
    CALL(void (*)(unsigned *, unsigned *, unsigned *), "LLVMGetVersion", &major, &minor, &patch);
    snprintf(version, sizeof version, "%u.%u.%u", major, minor, patch);
    need(!strcmp(version, arguments[2]), "it is LLVM %s, not %s", version, arguments[2]);
    printf("LLVM %s, %d names\n", version, names);

    for (int b = 0; b < 3; b++)
        for (int p = 0; p < 5; p++) {
            snprintf(name, sizeof name, "LLVMInitialize%s%s", backends[b], parts[p]);
            CALL(V0, name, );
        }

    options();
    trampoline();
    object("x86_64-unknown-linux-gnu", "out/elf-x64.o", "");
    object("aarch64-unknown-linux-gnu", "out/elf-arm64.o", "");
    object("arm64-apple-macosx14.0.0", "out/macho-arm64.o", "");
    object("x86_64-pc-windows-msvc", "out/coff-x64.o", "");
    object("aarch64-pc-windows-msvc", "out/coff-arm64.o", "");
    object("wasm32-unknown-wasi", "out/wasm.o", "");

    links("ld.lld -shared -o out/elf-x64.so out/elf-x64.o", "out/elf-x64.so");
    need(link_with("ld.lld -shared -o out/none.so out/not-there.o", &output) != 0 && strstr(output, "not-there.o"),
         "a link of a file that isn't there says: %s", output);
    links("ld.lld -shared -o out/elf-arm64.so out/elf-arm64.o", "out/elf-arm64.so");
    snprintf(name, sizeof name, "ld64.lld -dylib -arch arm64 -platform_version macos 14.0 14.0 %s%s -o out/macho-arm64.dylib out/macho-arm64.o",
             getenv("SDKROOT") ? "-lSystem -syslibroot " : "", getenv("SDKROOT") ? getenv("SDKROOT") : "");
    links(name, "out/macho-arm64.dylib");
    links("lld-link /nologo /dll /noentry /noimplib /export:answer /out:out/coff-x64.dll out/coff-x64.o", "out/coff-x64.dll");
    links("lld-link /nologo /dll /noentry /noimplib /export:answer /out:out/coff-arm64.dll out/coff-arm64.o", "out/coff-arm64.dll");
    links("wasm-ld --no-entry --export=answer -o out/answer.wasm out/wasm.o", "out/answer.wasm");

    /* zlib's and zstd's: a debug section of zeros all but goes away. */
    object("x86_64-unknown-linux-gnu", "out/debug.o", "module asm \".section .debug_zeros,\\22\\22,@progbits\"\nmodule asm \".zero 65536\"");
    links("ld.lld -shared -o out/debug.so out/debug.o", "out/debug.so");
    links("ld.lld -shared --compress-debug-sections=zlib -o out/debug-zlib.so out/debug.o", "out/debug-zlib.so");
    links("ld.lld -shared --compress-debug-sections=zstd -o out/debug-zstd.so out/debug.o", "out/debug-zstd.so");
    need(size_of("out/debug.so") > 65536 && size_of("out/debug-zlib.so") < 16384 && size_of("out/debug-zstd.so") < 16384,
         "debug sections are not compressed");

    {
        const char *triple = "x86_64-unknown-linux-gnu", *inputs[] = {"out/thin.bc"}, *kept[] = {"answer"};
        void *machine = machine_for(triple);
        int made = 0;
        need(!CALL(int (*)(void *, void *, const char *, const char *, char **), "SableLlvmThinBitcode", parse(triple, machine, ""),
                   machine, "thinlto-pre-link<O2>", inputs[0], &error), "ThinLTO's bitcode: %s", error);
        need(!CALL(int (*)(const char *const *, int, const char *const *, int, const char *, int, int, const char *, const char *, int *, char **),
                   "SableLlvmThinLink", inputs, 1, kept, 1, "", 2, 2, "", "out/thin", &made, &error), "ThinLTO's link: %s", error);
        need(made > 0, "ThinLTO made no object");
        snprintf(name, sizeof name, "ld.lld -shared -o out/thin.so out/thin.%d.obj", made - 1);
        links(name, "out/thin.so");
    }

#if defined(_WIN32)
    call("out\\coff-x64.dll");
#elif defined(__APPLE__)
    call("out/macho-arm64.dylib");
#elif defined(__aarch64__)
    call("out/elf-arm64.so");
#else
    call("out/elf-x64.so");
#endif
    fatal_error();
    printf("ok\n");
    return 0;
}
