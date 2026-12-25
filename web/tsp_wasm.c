// tsp_wasm.c - the interface between the algorithms and the web demo (docs/demo), compiled to WebAssembly by `make wasm`.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// JavaScript writes the coordinates into demo_coords(), calls demo_solve(), and reads the recorded frames back from memory.
// Frames come from the Trace hook.
// Some algorithms emit a great many, so when the buffer fills up, every other frame is dropped and from then on only every 2nd (4th, ...) is kept.

#include "../TravelingSalesmanProblem.h"
#include "../headers/AlgorithmRegistry.h"
#include "../headers/Trace.h"

#include <math.h>

#define MAX_CITIES 200
#define MAX_FRAMES 1024 // even

#define EXPORT(name) __attribute__((export_name(#name))) name

static double coords[2 * MAX_CITIES];
static unsigned int paths[MAX_FRAMES][MAX_CITIES];
static unsigned int counts[MAX_FRAMES]; // cities in the frame; fewer than N while a tour is under construction
static double costs[MAX_FRAMES];
static unsigned int numFrames, keepEvery, seen;

static void store(const unsigned int* path, unsigned int count, double cost) {
    if (numFrames == MAX_FRAMES) {
        for (unsigned int i = 1; i < MAX_FRAMES / 2; i++) {
            memcpy(paths[i], paths[2 * i], sizeof(paths[i]));
            counts[i] = counts[2 * i];
            costs[i] = costs[2 * i];
        }
        numFrames /= 2;
        keepEvery *= 2;
    }
    memcpy(paths[numFrames], path, count * sizeof(unsigned int));
    counts[numFrames] = count;
    costs[numFrames++] = cost;
}

static void onFrame(const unsigned int* path, unsigned int count, unsigned int n, double cost, void* ctx) {
    (void)n; (void)ctx;
    if (seen++ % keepEvery == 0) store(path, count, cost);
}

unsigned int EXPORT(demo_max_cities)(void) { return MAX_CITIES; }
unsigned int EXPORT(demo_num_algorithms)(void) { return NUM_ALGORITHMS; }
const char* EXPORT(demo_algorithm_id)(unsigned int i) { return ALGORITHMS[i].id; }
const char* EXPORT(demo_algorithm_name)(unsigned int i) { return ALGORITHMS[i].name; }
unsigned int EXPORT(demo_algorithm_limit)(unsigned int i) { return ALGORITHMS[i].maxVertices; }
int EXPORT(demo_algorithm_exact)(unsigned int i) { return ALGORITHMS[i].isExact; }

double* EXPORT(demo_coords)(void) { return coords; }
unsigned int* EXPORT(demo_frame_path)(unsigned int f) { return paths[f]; }
unsigned int EXPORT(demo_frame_count)(unsigned int f) { return counts[f]; }
double EXPORT(demo_frame_cost)(unsigned int f) { return costs[f]; }

// Returns the number of frames recorded (the last one is the final tour), or 0 on failure.
unsigned int EXPORT(demo_solve)(unsigned int algorithm, unsigned int n, unsigned int seed) {
    if (algorithm >= NUM_ALGORITHMS || n < 3 || n > MAX_CITIES) return 0;
    Graph* g = GraphCreate(n, 0, 1);
    if (!g) return 0;
    for (unsigned int i = n; i-- > 0;) // downwards: see TSPLIB.c
        for (unsigned int j = n; j-- > i + 1;)
            GraphAddWeightedEdge(g, i, j, hypot(coords[2 * i] - coords[2 * j], coords[2 * i + 1] - coords[2 * j + 1]));

    numFrames = seen = 0;
    keepEvery = 1;
    srand(seed);
    TraceSet(onFrame, NULL);
    Tour* t = ALGORITHMS[algorithm].solve(g);
    TraceSet(NULL, NULL);

    if (t) store(t->path, n, t->cost);
    else numFrames = 0;
    TourDestroy(&t);
    GraphDestroy(&g);
    return numFrames;
}