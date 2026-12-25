// AlgorithmRegistry.c - every TSP algorithm behind one signature. See AlgorithmRegistry.h.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "headers/AlgorithmRegistry.h"
#include "headers/ATSP.h"

#include <string.h>

static Tour* nearestNeighbour(const Graph* g) { return NearestNeighbour_FindTour(g, 0); }

// The improvement methods refine a Nearest Neighbour tour, as in TSPTest.c.
static Tour* improve(const Graph* g, Tour* (*method)(const Graph*, Tour*)) {
    Tour* seed = nearestNeighbour(g);
    return seed ? method(g, seed) : NULL; // works in place and returns the seed
}
static Tour* twoOpt(const Graph* g) { return improve(g, TwoOpt_ImproveTour); }
static Tour* orOpt(const Graph* g) { return improve(g, OrOpt_ImproveTour); }
static Tour* threeOpt(const Graph* g) { return improve(g, ThreeOpt_ImproveTour); }
static Tour* linKernighan(const Graph* g) { return improve(g, LinKernighan_ImproveTour); }

static Tour* simulatedAnnealing(const Graph* g) {
    Tour* seed = nearestNeighbour(g);
    if (!seed) return NULL;
    Tour* tour = SimulatedAnnealing_FindTour(g, seed->path);
    TourDestroy(&seed);
    return tour;
}

static Tour* iteratedLocalSearchFor(const Graph* g, double seconds) {
    return GraphIsDigraph(g) ? ATSP_IteratedLocalSearch(g, seconds) : IteratedLocalSearch_FindTourTimed(g, seconds);
}
static Tour* iteratedLocalSearch(const Graph* g) { return iteratedLocalSearchFor(g, 0.0); }

const Algorithm ALGORITHMS[] = {
    // id             name                         exact rand  max digraph function
    {"brute",        "Brute-Force",                 1, 0,  10, 0, ExhaustiveSearch_FindTour, NULL},
    {"brute-pruned", "Brute-Force w/ Pruning",      1, 0,  12, 0, ExhaustiveSearchPruning_FindTour, NULL},
    {"bnb",          "Branch & Bound",              1, 0,  15, 0, BranchAndBound_FindTour, NULL},
    {"held-karp",    "Held-Karp",                   1, 0,  20, 1, HeldKarp_FindTour, NULL},
    {"bnb-1tree",    "Branch & Bound (1-tree)",     1, 0,  70, 0, BranchAndBoundOneTree_FindTour, NULL},
    {"bnc",          "Branch & Cut",                1, 0, 100, 0, BranchAndCut_FindTour, NULL},
    {"nn",           "Nearest Neighbour",           0, 0,   0, 1, nearestNeighbour, NULL},
    {"greedy",       "Greedy",                      0, 0,   0, 0, Greedy_FindTour, NULL},
    {"nearest-ins",  "Nearest Insertion",           0, 0,   0, 0, NearestInsertion_FindTour, NULL},
    {"farthest-ins", "Farthest Insertion",          0, 0,   0, 0, FarthestInsertion_FindTour, NULL},
    {"savings",      "Clarke-Wright Savings",      0, 0,   0, 0, ClarkeWright_FindTour, NULL},
    {"christofides", "Christofides",               0, 0,   0, 0, Christofides_FindTour, NULL},
    {"2opt",         "2-Opt",                      0, 0,   0, 0, twoOpt, NULL},
    {"oropt",        "Or-Opt",                     0, 0,   0, 0, orOpt, NULL},
    {"3opt",         "3-Opt",                      0, 0, 100, 0, threeOpt, NULL},
    {"lk",           "Lin-Kernighan",              0, 0,   0, 0, linKernighan, NULL},
    {"sa",           "Simulated Annealing",        0, 1,   0, 0, simulatedAnnealing, NULL},
    {"aco",          "Ant Colony",                 0, 1,  60, 0, AntColony_FindTour, NULL},
    {"tabu",         "Tabu Search",                0, 0, 100, 0, TabuSearch_FindTour, NULL},
    {"grasp",        "GRASP",                      0, 1,   0, 0, GRASP_FindTour, NULL},
    {"ispo",         "ISPO",                       0, 1, 100, 0, ISPO_FindTour, NULL},
    {"ga",           "Genetic Algorithm",          0, 1, 100, 0, GeneticAlgorithm_FindTour, NULL},
    {"ils",          "Iterated Local Search",      0, 1,   0, 1, iteratedLocalSearch, iteratedLocalSearchFor},
};
const unsigned int NUM_ALGORITHMS = sizeof(ALGORITHMS) / sizeof(ALGORITHMS[0]);

const Algorithm* AlgorithmFind(const char* id) {
    for (unsigned int i = 0; i < NUM_ALGORITHMS; i++) if (!strcmp(ALGORITHMS[i].id, id)) return &ALGORITHMS[i];
    return NULL;
}