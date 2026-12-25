// TSPTest.c - Tests different versions of TSP algorithms with NamedGraph.
//
// Nelson Ramos, 124921.
//
// November, 2025.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "TravelingSalesmanProblem.h"
#include "headers/AlgorithmRegistry.h"
#include "headers/GraphFactory.h"
#include "headers/LowerBounds.h"
#include "headers/Timer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    NamedGraph* (*graphCreator)(void);     // generic function pointer to graph creation function
    const char* name;                      // Name for display
    double optimal;                        // optimal TSP solution (-1: unknown)
} GraphTestCase;

static void testRunNamedGraph(GraphTestCase testCase);
static void runTSPAlgorithms(NamedGraph* namedGraph, const char* graphName, double actualCost, const Tour* heldKarpTour);
static void executeDisplay(NamedGraph* namedGraph, const Algorithm* algorithm);

// cppcheck-suppress constParameter
int main(int argc, char* argv[]) {
    // ./TSP_COMPARISON [count] [seed]: the seed is printed, so that any run can be repeated.
    unsigned int seed = argc > 2 ? (unsigned int)strtoul(argv[2], NULL, 10) : (unsigned int)time(NULL);
    srand(seed);
    printf("Seed: %u\n", seed);

    GraphTestCase tests[] = {
        {CreateGraphAula, "Graph Aula", -1},
        {CreateTriangleGraph3, "Triangle (3 nodes)", -1},          // smallest TSP: one tour
        {CreateSquareGraph4, "Square w/ diagonals (4 nodes)", -1}, // smallest with a real 2-Opt choice
        {CreateAveiroCitiesGraph, "Aveiro District Cities", -1},
        {CreatePortugal12CitiesGraph, "Graph 12 Portuguese Cities", -1},
        {CreateEurope12CitiesGraph, "Graph 12 European Cities", -1},
        {CreateMatrixGraph15, "Matrix Graph 15 Nodes", -1},
        {CreateMatrixGraph20, "Matrix Graph 20 Nodes", -1},
        {CreateEuclideanGraph15, "Euclidean Graph 15 Nodes", -1},
        {CreateNonMetricGraph8, "Non-Metric Graph 8 Nodes", -1}, // triangle inequality violated (HK still exact)
        {CreateEil51Graph, "TSPLIB - Eil51", 426},
        {CreateOliver30Graph, "TSPLIB - Oliver30", 420},
        {CreateSwiss42Graph, "TSPLIB - Swiss42", 1273},
        {CreateBays29Graph, "TSPLIB - Bays29", 2020},
        {CreateKroA100Graph, "TSPLIB - kroA100", 21282},
        {CreateA280Graph, "TSPLIB - A280", 2579} // largest instance; the cubic methods (3-Opt/Tabu/ACO) are gated off for it.
    };
    // Add your own! (Add in GraphFactory.c/.h (prototype!) and call here!). See GraphFactory.c for more info.

    int numTests = sizeof(tests) / sizeof(tests[0]); int count = numTests;
    if (argc > 1) {
        int arg = atoi(argv[1]);
        if (arg > 0 && arg <= numTests) count = arg;
        else printf("Invalid count or count exceeds available tests. Running all %d tests.\n", numTests);
    }

    printf("Running %d graph test(s)...\n", count);
    for (int i = 0; i < count; i++) testRunNamedGraph(tests[i]);

    printf("All graphs tested.\n");
    return 0;
}

// helper: creates, tests, and destroys a NamedGraph
static void testRunNamedGraph(GraphTestCase testCase) {
    NamedGraph* namedGraph = testCase.graphCreator();

    if (!namedGraph) return;
    if (!namedGraph->g) { NamedGraphDestroy(&namedGraph); return; }

    unsigned int numVertices = GraphGetNumVertices(namedGraph->g);
    double actualBestCost = testCase.optimal;
    Tour* heldKarpTour = NULL;

    if (numVertices <= 20 && testCase.optimal == -1) {
        heldKarpTour = HeldKarp_FindTour(namedGraph->g);
        if (heldKarpTour) {
            TourMapCityNames(heldKarpTour, namedGraph);
            actualBestCost = heldKarpTour->cost;
        }
    }

    runTSPAlgorithms(namedGraph, testCase.name, actualBestCost, heldKarpTour);

    if (heldKarpTour) TourDestroy(&heldKarpTour);
    NamedGraphDestroy(&namedGraph);
}

// runs every algorithm of AlgorithmRegistry.c
static void runTSPAlgorithms(NamedGraph* namedGraph, const char* graphName, double actualCost, const Tour* heldKarpTour) {
    printf("\n\n\t\tTESTING GRAPH: %s\n", graphName);

    const Graph* g = namedGraph->g;
    printf("\t**LOWER BOUNDS: %.2f (MST) | %.2f (HKLR)**\n", LowerBound_MST(g), LowerBound_HeldKarp(g));
    if (actualCost != -1) printf("\t     Actual Best Cost: %.2f (%s)\n", actualCost, heldKarpTour ? "by HK DP" : "by TSPLIB");

    for (unsigned int i = 0; i < NUM_ALGORITHMS; i++) {
        if (heldKarpTour && !strcmp(ALGORITHMS[i].id, "held-karp")) { // already run, for the actual best cost
            printf("\n[%s]\n", ALGORITHMS[i].name);
            TourDisplay(heldKarpTour);
        } else executeDisplay(namedGraph, &ALGORITHMS[i]);
    }

    printf("TESTING COMPLETE: %s\n", graphName);
}

// helper: runs an algorithm and displays its Tour, unless the graph is too large for it
static void executeDisplay(NamedGraph* namedGraph, const Algorithm* algorithm) {
    unsigned int numVertices = GraphGetNumVertices(namedGraph->g);
    printf("\n[%s]\n", algorithm->name);

    if (algorithm->maxVertices > 0 && numVertices > algorithm->maxVertices) {
        printf("Disabled because graph has too many vertices (%u > %u) and it would be too slow.\n", numVertices, algorithm->maxVertices);
        return;
    }

    double start = TimerNow();
    Tour* tour = algorithm->solve(namedGraph->g);
    double seconds = TimerNow() - start;
    if (!tour) return;

    TourMapCityNames(tour, namedGraph);
    if (!TourInvariant(tour, numVertices)) fprintf(stderr, "Error: %s returned an invalid tour.\n", algorithm->name);
    TourDisplay(tour);
    printf("  Time: %.4f s\n", seconds);
    TourDestroy(&tour);
}
