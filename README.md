# DABU - .NET Xamarin/MAUI Assembly Blob Unpacker

DABU unpacks .NET assemblies (DLL files) from Xamarin/MAUI `assemblies.blob` stores. It is a small C library that parses raw bytes and exposes the result through an opaque context, with a CLI and Python bindings built on top.

- `dabu.c` / `dabu.h`: the library
- `cli/`: command-line tool
- `py/`: Python bindings (CPython C-API)
- `fuzz/`: libFuzzer harnesses, corpora and regression inputs
- Java bindings via JNI are planned

## C Library Interface

The library never opens files. Callers read the blob (and optionally the manifest) into memory and hand DABU the bytes; file I/O lives in the CLI and the bindings.

```c
#include "dabu.h"

typedef struct dabu_ctx dabu_ctx;            /* opaque */

typedef struct dabu_assembly {
    uint64_t       hash64;
    uint32_t       hash32;
    uint32_t       blob_id;
    uint32_t       blob_idx;
    size_t         size;                     /* decompressed size */
    const uint8_t *data;                     /* decompressed assembly, owned by ctx */
    /* name is filled when a manifest is supplied */
} dabu_assembly;

enum dabu_err {
    DABU_OK = 0,
    DABU_ERR_INVALID_ARG,
    DABU_ERR_TRUNCATED,
    DABU_ERR_BAD_MAGIC,
    DABU_ERR_BAD_VERSION,
    DABU_ERR_BAD_ENTRY_COUNT,
    DABU_ERR_BAD_DESCRIPTOR,
    DABU_ERR_BAD_PAYLOAD,
    DABU_ERR_DECOMPRESS,
    DABU_ERR_OOM,
    DABU_ERR_NOT_FOUND,
    DABU_ERR__COUNT
};
typedef enum dabu_err dabu_err;

dabu_err dabu_parse_blob    (dabu_ctx **ctx, const uint8_t *blob, size_t blob_len);
dabu_err dabu_parse_manifest(dabu_ctx **ctx, const uint8_t *manifest, size_t manifest_len);
dabu_err dabu_parse         (dabu_ctx **ctx, const uint8_t *blob, size_t blob_len,
                                             const uint8_t *manifest, size_t manifest_len); /* manifest may be NULL */

size_t               dabu_count(const dabu_ctx *ctx);
const dabu_assembly *dabu_get  (const dabu_ctx *ctx, size_t index);   /* NULL if index >= count */
void                 dabu_free (dabu_ctx **ctx);
const char          *dabu_strerror(dabu_err err);
```

Contract:

- On any error the return value is the reason, `*ctx` is `NULL` and nothing is allocated.
- On success everything reachable from the context (assemblies, their data) is valid until `dabu_free()`, which also sets `*ctx` to `NULL`.
- All sizes and offsets read from the blob are validated against the input length before use; a malformed blob yields an error code, never a crash.

### Example (C)

```c
#include <stdio.h>
#include <stdlib.h>
#include "dabu.h"

int main(int argc, char *argv[])
{
    if (argc < 2) { fprintf(stderr, "%s <assemblies.blob>\n", argv[0]); return 1; }

    /* read the file into memory (error handling elided) */
    FILE *f = fopen(argv[1], "rb");
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    uint8_t *buf = malloc(n); fread(buf, 1, n, f); fclose(f);

    dabu_ctx *ctx = NULL;
    dabu_err err = dabu_parse_blob(&ctx, buf, (size_t)n);
    if (err != DABU_OK) {
        fprintf(stderr, "parse failed: %s\n", dabu_strerror(err));
        free(buf);
        return 1;
    }

    for (size_t i = 0; i < dabu_count(ctx); i++) {
        const dabu_assembly *a = dabu_get(ctx, i);
        printf("0x%08x  %zu bytes\n", a->hash32, a->size);
    }

    dabu_free(&ctx);
    free(buf);
    return 0;
}
```

## CLI

```sh
cmake -S cli -B cli/build -G Ninja
ninja -C cli/build
./cli/build/dabu_cli assemblies.blob
```

Prints the assemblies found in the blob. If a sibling `assemblies.manifest` exists it is used to resolve names. Run with `-h` for the extraction flags.

## Fuzzing

The parser is fuzzed continuously with libFuzzer under AddressSanitizer and UndefinedBehaviorSanitizer. The redesign of the API around byte buffers was done for this purpose: the earlier file-path interface could only be fuzzed out of process and could not reach the manifest parser at all.

### Layout

```
fuzz/
  mkseed.py              generates a minimal valid blob
  blob_parser/
    CMakeLists.txt       standalone libFuzzer build (clang only)
    fuzz_parse_blob.c    harness for dabu_parse_blob()
    dabu.dict            XABA/XALZ magics and the v1 version word
    seeds/               hand-picked starting inputs (read-only)
    corpus/              fuzzer-generated inputs (written by the fuzzer)
    regressions/         minimised reproducers of fixed bugs
```

### Build and run

```sh
cmake -S fuzz/blob_parser -B build-fuzz -DCMAKE_C_COMPILER=clang
cmake --build build-fuzz
cd fuzz/blob_parser
../../build-fuzz/fuzz_blob_parse corpus/ seeds/ -dict=dabu.dict
```

Replay the regression inputs without fuzzing (use this as a CI gate):

```sh
../../build-fuzz/fuzz_blob_parse -runs=0 regressions/
```

Minimise the corpus before committing it:

```sh
../../build-fuzz/fuzz_blob_parse -merge=1 corpus_min/ corpus/ seeds/ && rm -rf corpus && mv corpus_min corpus
```

### Harness

The harness feeds the raw input to `dabu_parse_blob()`, asserts the API contract (failure implies `ctx == NULL`; `dabu_get(ctx, count)` returns `NULL`; `dabu_free()` nulls the pointer) and touches the first and last byte of every decompressed assembly so an undersized buffer is reported by ASan rather than going unnoticed.

### Findings

Each fix commit quotes the sanitizer report and names the reproducer under `regressions/`. In order of discovery on the `fuzzable_api` branch:

| # | Class | Where | How found |
| --- | --- | --- | --- |
| 1 | Undersized allocation (`sizeof` of a pointer, not the struct) | context allocation | UBSan, seed input, no mutation |
| 2 | Heap over-read: decompressed size passed as compressed length | LZ4 call | ASan, seed input, no mutation |
| 3 | Context leaked on error path | truncated-descriptor checks | harness contract assert |
| 4 | Unbounded allocation from header count | assembly table | ASan allocation-size-too-big, 2 mutations |
| 5 | Heap over-read: descriptor range not checked against blob | LZ4 call | ASan, truncated seed |
| 6 | Heap over-read: 12-byte window in payload bounds check | LZ4 call | ASan |

Findings 1 and 2 were present in code that ran correctly in the CLI and the Python extension: the overflows landed in allocator slack and nothing observed them until the sanitizers did.

### Earlier AFL++ session

Before the redesign the CLI binary was fuzzed with AFL++ in `@@` (file) mode. That session found segmentation faults and assertion failures which were fixed and verified in a follow-up run; its screenshots are kept for reference.

![](cli/fuzz/sc/discovery_7b99dd42d268d8b1826941096e5be55348641003.png)
![](cli/fuzz/sc/bugfixes_7b99dd42d268d8b1826941096e5be55348641003.png)

Its limits motivated the current setup: one input per process, no sanitizers, and the manifest read from a path the fuzzer could not mutate.

## Python Bindings

The module wraps the same byte-based API: pass `bytes`, get a list back.

```python
import dabu

with open("assemblies.blob", "rb") as f:
    blob = f.read()

for a in dabu.parse(blob):          # optional second argument: manifest bytes
    print(hex(a["hash32"]), a["size"])
```

Build and install:

```sh
cd py
python setup.py build
python setup.py install
```

See `py/example.py` for a filter over common system assemblies.

## TODO

- [ ] Harnesses for `dabu_parse_manifest()` and the combined `dabu_parse()` (both implemented, not yet fuzzed)
- [ ] CI job: build the harness, replay `regressions/`, run a 60-second smoke fuzz
- [ ] Finalize Java binding via JNI

