// tsp_wasm.c - the interface between the algorithms and the web demo (docs/demo), compiled to WebAssembly by `make wasm`.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// JavaScript writes the distances into demo_distances() (and what else the problem has), calls demo_solve() or demo_solve_routes(), and reads the recorded frames back from memory.
// Frames come from the Trace hook.
// Some algorithms emit a great many, so when the buffer fills up, every other frame is dropped and from then on only every 2nd (4th, ...) is kept.

#include "../TravelingSalesmanProblem.h"
#include "../headers/AlgorithmRegistry.h"
#include "../headers/CVRP.h"
#include "../headers/Trace.h"

#include <math.h>

#define MAX_CITIES 200
#define MAX_FRAMES 1024 // even
#define MAX_LENGTH (2 * MAX_CITIES) // of a frame: CVRP routes repeat the depot (see Trace.h)
#define CVRP_DEMO_ITERATIONS 60000

#define EXPORT(name) __attribute__((export_name(#name))) name

static double distances[MAX_CITIES * MAX_CITIES]; // n*n of them: from row to column
static unsigned int demands[MAX_CITIES];          // vehicle routing only, like the next ones; city 0 is the depot
static double ready[MAX_CITIES], due[MAX_CITIES], service[MAX_CITIES];
static unsigned int paths[MAX_FRAMES][MAX_LENGTH];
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
    if (count > MAX_LENGTH) return;
    if (seen++ % keepEvery == 0) store(path, count, cost);
}

unsigned int EXPORT(demo_max_cities)(void) { return MAX_CITIES; }
unsigned int EXPORT(demo_num_algorithms)(void) { return NUM_ALGORITHMS; }
const char* EXPORT(demo_algorithm_id)(unsigned int i) { return ALGORITHMS[i].id; }
const char* EXPORT(demo_algorithm_name)(unsigned int i) { return ALGORITHMS[i].name; }
unsigned int EXPORT(demo_algorithm_limit)(unsigned int i) { return ALGORITHMS[i].maxVertices; }
int EXPORT(demo_algorithm_exact)(unsigned int i) { return ALGORITHMS[i].isExact; }

int EXPORT(demo_algorithm_digraphs)(unsigned int i) { return ALGORITHMS[i].takesDigraphs; }

double* EXPORT(demo_distances)(void) { return distances; }
unsigned int* EXPORT(demo_frame_path)(unsigned int f) { return paths[f]; }
unsigned int EXPORT(demo_frame_count)(unsigned int f) { return counts[f]; }
double EXPORT(demo_frame_cost)(unsigned int f) { return costs[f]; }

unsigned int* EXPORT(demo_demands)(void) { return demands; }
double* EXPORT(demo_ready)(void) { return ready; }
double* EXPORT(demo_due)(void) { return due; }
double* EXPORT(demo_service)(void) { return service; }

static Graph* buildGraph(unsigned int n, int directed) {
    Graph* g = n >= 3 && n <= MAX_CITIES ? GraphCreate(n, directed, 1) : NULL;
    for (unsigned int i = n; g && i-- > 0;) // downwards: see TSPLIB.c
        for (unsigned int j = n; j-- > (directed ? 0 : i + 1);)
            if (i != j) GraphAddWeightedEdge(g, i, j, distances[(size_t)i * n + j]);
    return g;
}

static void startRecording(unsigned int seed) {
    numFrames = seen = 0;
    keepEvery = 1;
    srand(seed);
    TraceSet(onFrame, NULL);
}

// Returns the number of frames recorded (the last one is the final tour), or 0 on failure.
unsigned int EXPORT(demo_solve)(unsigned int algorithm, unsigned int n, int directed, unsigned int seed) {
    int known = algorithm < NUM_ALGORITHMS && (!directed || ALGORITHMS[algorithm].takesDigraphs);
    Graph* g = known ? buildGraph(n, directed) : NULL;
    if (!g) return 0;
    startRecording(seed);
    Tour* t = ALGORITHMS[algorithm].solve(g);
    TraceSet(NULL, NULL);

    if (t) store(t->path, n, t->cost);
    else numFrames = 0;
    TourDestroy(&t);
    GraphDestroy(&g);
    return numFrames;
}

// The same for vehicle routing. improve: 0 = savings only, 1 = savings, then ruin & recreate. timed: with time windows.
unsigned int EXPORT(demo_solve_routes)(int improve, unsigned int n, unsigned int capacity, int timed, unsigned int seed) {
    Graph* g = buildGraph(n, 0);
    if (!g) return 0;
    CVRPInstance in = { .g = g, .demand = demands, .capacity = capacity };
    if (timed) { in.ready = ready; in.due = due; in.service = service; }
    startRecording(seed);
    CVRPSolution* s = improve ? CVRP_RuinRecreate(&in, CVRP_DEMO_ITERATIONS, 0.0) : CVRP_ClarkeWright(&in);
    TraceSet(NULL, NULL);

    if (s) {
        unsigned int path[MAX_LENGTH], count = 0;
        path[count++] = in.depot;
        for (unsigned int r = 0; r < s->numRoutes; r++) {
            for (unsigned int i = s->start[r]; i < s->start[r + 1]; i++) path[count++] = s->customers[i];
            path[count++] = in.depot;
        }
        store(path, count, s->cost);
    } else numFrames = 0;
    CVRPSolutionDestroy(&s);
    GraphDestroy(&g);
    return numFrames;
}
