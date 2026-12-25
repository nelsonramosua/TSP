// LinKernighan.c - Improves a tour with the Lin-Kernighan variable-depth local search.
//
// Each move costs O(N) at worst; only cities near a change are looked at again.
//
// Nelson Ramos, 124921.
//
// September, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// Lin-Kernighan generalises 2-Opt/3-Opt: instead of a fixed number of edges, it exchanges a *chain* of them, going deeper while the edges removed outweigh those added, and only the total has to be an improvement.
// The search itself is in LocalSearch.c, which other algorithms also use; it complements the chains with Or-Opt moves, which chains of reversals miss.
// This is a depth-bounded LK, not the full Lin-Kernighan-Helsgaun.

// Resources used:
// https://en.wikipedia.org/wiki/Lin%E2%80%93Kernighan_heuristic
// "An Effective Heuristic Algorithm for the TSP", Lin & Kernighan (1973).

#include "../../TravelingSalesmanProblem.h"
#include "../../headers/LocalSearch.h"
#include "../../headers/Trace.h"

#include <stdio.h>
#include <string.h>

Tour* LinKernighan_ImproveTour(const Graph* g, Tour* initialTour) {
    if (!initialTour) return NULL;
    LocalSearch* s = LocalSearchCreate(g);
    if (!s) return initialTour;
    unsigned int n = s->n;

    printf("  Starting Lin-Kernighan. Initial Cost: %.2f\n", initialTour->cost);
    double cost = LocalSearchSetTour(s, initialTour->path);
    TraceEmit(s->tour, n, n, cost); // frame: seed tour

    s->traced = 1;
    LocalSearchDescend(s);
    cost = LocalSearchCost(s);
    if (cost < initialTour->cost) {
        memcpy(initialTour->path, s->tour, n * sizeof(unsigned int));
        initialTour->path[n] = initialTour->path[0]; // close cycle
        initialTour->cost = cost;
    }

    printf("  Final Cost after Lin-Kernighan: %.2f\n", initialTour->cost);
    LocalSearchDestroy(&s);
    return initialTour;
}
