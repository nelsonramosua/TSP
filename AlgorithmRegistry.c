// AlgorithmRegistry.c - every TSP algorithm behind one signature. See AlgorithmRegistry.h.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "headers/AlgorithmRegistry.h"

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

const Algorithm ALGORITHMS[] = {
    // id             name                         exact rand  max  function
    {"brute",        "Brute-Force",                 1, 0,  10, ExhaustiveSearch_FindTour},
    {"brute-pruned", "Brute-Force w/ Pruning",      1, 0,  12, ExhaustiveSearchPruning_FindTour},
    {"bnb",          "Branch & Bound",              1, 0,  15, BranchAndBound_FindTour},
    {"held-karp",    "Held-Karp",                   1, 0,  20, HeldKarp_FindTour},
    {"bnb-1tree",    "Branch & Bound (1-tree)",     1, 0,  70, BranchAndBoundOneTree_FindTour},
    {"nn",           "Nearest Neighbour",           0, 0,   0, nearestNeighbour},
    {"greedy",       "Greedy",                      0, 0,   0, Greedy_FindTour},
    {"nearest-ins",  "Nearest Insertion",           0, 0,   0, NearestInsertion_FindTour},
    {"farthest-ins", "Farthest Insertion",          0, 0,   0, FarthestInsertion_FindTour},
    {"savings",      "Clarke-Wright Savings",       0, 0,   0, ClarkeWright_FindTour},
    {"christofides", "Christofides",               0, 0,   0, Christofides_FindTour},
    {"2opt",         "2-Opt",                      0, 0,   0, twoOpt},
    {"oropt",        "Or-Opt",                     0, 0,   0, orOpt},
    {"3opt",         "3-Opt",                      0, 0,  60, threeOpt},
    {"lk",           "Lin-Kernighan",              0, 0,   0, linKernighan},
    {"sa",           "Simulated Annealing",        0, 1,   0, simulatedAnnealing},
    {"aco",          "Ant Colony",                 0, 1,  60, AntColony_FindTour},
    {"tabu",         "Tabu Search",                0, 0,  60, TabuSearch_FindTour},
    {"grasp",        "GRASP",                      0, 1,   0, GRASP_FindTour},
    {"ispo",         "ISPO",                       0, 1, 100, ISPO_FindTour},
    {"ga",           "Genetic Algorithm",          0, 1,  55, GeneticAlgorithm_FindTour},
    {"ils",          "Iterated Local Search",      0, 1,   0, IteratedLocalSearch_FindTour},
};
const unsigned int NUM_ALGORITHMS = sizeof(ALGORITHMS) / sizeof(ALGORITHMS[0]);

const Algorithm* AlgorithmFind(const char* id) {
    for (unsigned int i = 0; i < NUM_ALGORITHMS; i++) if (!strcmp(ALGORITHMS[i].id, id)) return &ALGORITHMS[i];
    return NULL;
}