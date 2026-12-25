// fuzz_readers.c - feeds damaged files to the TSPLIB and Solomon readers.
// A file must either be refused or give a sound instance, and never crash, leak or read outside its memory (which the sanitizers check).
//
// It works in two ways:
//   - with libFuzzer (`make fuzz-libfuzzer`, needs clang), which learns from the code each file reaches;
//   - on its own (`make fuzz`, any compiler): random changes to the files given.
//     Usage: fuzz_readers <seconds> <seed> <file>...
//     The file being tried is always in $FUZZ_FILE (or ./fuzz-input), so it is there to look at after a crash.
//     With 0 seconds it only tries the given files as they are, to repeat a crash.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "../headers/TSPLIB.h"
#include "../headers/Timer.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_BYTES 65536
#define MAX_FILES 64

static const char* inputPath(void) {
    const char* path = getenv("FUZZ_FILE");
    return path ? path : "fuzz-input";
}

// abort() makes both fuzzers stop and keep the file
#define REQUIRE(cond) do { if (!(cond)) { perror("broken promise: " #cond); abort(); } } while (0)

static void checkInstance(TSPLIBInstance* in, int isSolomon) {
    if (!in) return; // refused
    unsigned int n = in->dimension;
    REQUIRE(n >= 2 && n <= TSPLIB_MAX_DIMENSION);
    REQUIRE(in->graph && GraphGetNumVertices(in->graph->g) == n);
    REQUIRE(memchr(in->name, '\0', sizeof(in->name)));
    for (unsigned int i = 0; i < n; i++)
        for (unsigned int j = 0; j < n; j++) {
            if (i == j) continue;
            double w = GetEdgeWeight(in->graph->g, i, j);
            REQUIRE(isfinite(w) && w >= 0.0);
        }
    REQUIRE(in->depot < n);
    REQUIRE(!in->demand || in->capacity >= 1);
    REQUIRE(!isSolomon || (in->demand && in->ready && in->due && in->service));
    for (unsigned int i = 0; isSolomon && i < n; i++) REQUIRE(in->ready[i] >= 0.0 && in->ready[i] <= in->due[i] && in->service[i] >= 0.0);
    TSPLIBDestroy(&in);
}

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size);
int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    FILE* f = fopen(inputPath(), "wb");
    if (!f) { perror(inputPath()); exit(2); }
    size_t written = fwrite(data, 1, size, f);
    if (fclose(f) != 0 || written != size) { perror(inputPath()); exit(2); }

    checkInstance(TSPLIBRead(inputPath()), 0);
    checkInstance(SolomonRead(inputPath()), 1);
    return 0;
}

#ifdef FUZZ_STANDALONE

#if defined(__SANITIZE_ADDRESS__)
#include <sanitizer/common_interface_defs.h>
#endif

typedef struct { uint8_t* bytes; size_t size; } Buffer;

static unsigned int below(unsigned int limit) { return (unsigned int)rand() % limit; }

static Buffer readAll(const char* path) {
    Buffer b = { malloc(MAX_BYTES), 0 };
    FILE* f = fopen(path, "rb");
    if (!f || !b.bytes) { perror(path); exit(2); }
    b.size = fread(b.bytes, 1, MAX_BYTES, f);
    fclose(f);
    return b;
}

// replaces `removed` bytes at `at` by `size` new ones, if there is room
static void splice(Buffer* b, size_t at, size_t removed, const void* bytes, size_t size) {
    if (b->size - removed + size > MAX_BYTES) return;
    memmove(b->bytes + at + size, b->bytes + at + removed, b->size - at - removed);
    memcpy(b->bytes + at, bytes, size);
    b->size += size - removed;
}

// start and length of a random line (with its end), or of a random word
static size_t pick(const Buffer* b, int isLine, size_t* length) {
    const char* ends = isLine ? "\n" : " \n:";
    size_t from = below((unsigned int)b->size), to = from;
    while (from > 0 && !strchr(ends, b->bytes[from - 1])) from--;
    while (to < b->size && !strchr(ends, b->bytes[to])) to++;
    *length = to - from + (isLine && to < b->size);
    return from;
}

static void mutate(Buffer* b, const Buffer* other) {
    static const char* const words[] = {
        "0", "1", "-1", "2", "3", "40", "41", "128", "129", "2147483647", "2147483648", "4294967296", "99999999999999999999", "-0", "0.5", "1e200", "1e308", "-1e308", "1e999", "nan", "inf", "0x10", "",
        "TSP", "ATSP", "CVRP", "EUC_2D", "CEIL_2D", "MAN_2D", "MAX_2D", "GEO", "ATT", "EXPLICIT", "FULL_MATRIX", "UPPER_ROW", "LOWER_ROW", "UPPER_DIAG_ROW", "LOWER_DIAG_ROW",
        "NAME", "TYPE", "DIMENSION", "CAPACITY", "EDGE_WEIGHT_TYPE", "EDGE_WEIGHT_FORMAT", "NODE_COORD_SECTION", "EDGE_WEIGHT_SECTION", "DEMAND_SECTION", "DEPOT_SECTION", "DISPLAY_DATA_SECTION", "EOF", "SERVICE", "TIME",
    };
    if (b->size == 0) { splice(b, 0, 0, other->bytes, other->size); return; }
    size_t length, otherLength, at;
    switch (below(8)) {
        case 0: case 1: case 2: { // another word
            const char* word = words[below(sizeof(words) / sizeof(words[0]))];
            at = pick(b, 0, &length);
            splice(b, at, length, word, strlen(word));
            break;
        }
        case 3: // no line
            at = pick(b, 1, &length);
            splice(b, at, length, "", 0);
            break;
        case 4: case 5: { // a line from this file or another, in some other place
            uint8_t copy[1024];
            const Buffer* from = below(2) || other->size == 0 ? b : other;
            size_t start = pick(from, 1, &otherLength);
            if (otherLength > sizeof(copy)) otherLength = sizeof(copy);
            memcpy(copy, from->bytes + start, otherLength);
            at = pick(b, 1, &length);
            splice(b, at, 0, copy, otherLength);
            break;
        }
        case 6: b->bytes[below((unsigned int)b->size)] = (uint8_t)below(256); break;
        default: if (below(4) == 0) b->size = below((unsigned int)b->size); break; // cut short
    }
}

int main(int argc, char** argv) {
    if (argc < 4 || argc - 3 > MAX_FILES) { fprintf(stderr, "Usage: %s <seconds> <seed> <file>...\n", argv[0]); return 2; }
    double seconds = atof(argv[1]);
    unsigned int numFiles = (unsigned int)argc - 3;
    srand((unsigned int)strtoul(argv[2], NULL, 10));

    // The readers explain every refusal on stderr: hide that, but not what the sanitizers have to say
#if defined(__SANITIZE_ADDRESS__)
    __sanitizer_set_report_fd((void*)(intptr_t)dup(STDERR_FILENO));
#endif
    if (!freopen("/dev/null", "w", stderr)) return 2;

    Buffer files[MAX_FILES];
    for (unsigned int i = 0; i < numFiles; i++) {
        files[i] = readAll(argv[3 + i]);
        LLVMFuzzerTestOneInput(files[i].bytes, files[i].size);
    }

    Buffer b = { malloc(MAX_BYTES), 0 };
    if (!b.bytes) return 2;
    unsigned long tried = 0;
    for (double start = TimerNow(); TimerNow() - start < seconds; tried++) {
        const Buffer* source = &files[below(numFiles)];
        memcpy(b.bytes, source->bytes, source->size);
        b.size = source->size;
        for (unsigned int k = 1 + below(6); k > 0; k--) mutate(&b, &files[below(numFiles)]);
        LLVMFuzzerTestOneInput(b.bytes, b.size);
    }
    printf("%u files and %lu damaged ones: no problems.\n", numFiles, tried);

    free(b.bytes);
    for (unsigned int i = 0; i < numFiles; i++) free(files[i].bytes);
    remove(inputPath());
    return 0;
}

#endif
