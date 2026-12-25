// IteratedLocalSearch.c - Iterated Local Search (ILS) for TSP: Lin-Kernighan + Or-Opt descent, kicked by exchanging two stretches of the tour.
//
// ILS_MULTIPLIER * N kicks (or as many as fit in the time given); each one costs O(N) at worst, usually far less.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// GRASP restarts from scratch every time and so throws away everything it learned. ILS instead keeps ONE good tour and repeats:
//   1. Kick: swap two short neighbouring stretches of the tour. That reverses nothing, so 2-Opt and Lin-Kernighan, whose moves are all reversals, cannot easily undo it.
//   2. Descend, but only around the cities the kick touched.
//   3. Keep the result if it is not worse, otherwise roll back.
// Because the kick is local, step 2 looks at a handful of cities instead of all N, so tens of thousands of kicks fit in a second.
// All of the machinery is in LocalSearch.c.

// Resources used:
// Lourenço, Martin & Stützle, "Iterated Local Search" (2003).

#include "../../TravelingSalesmanProblem.h"
#include "../../headers/LocalSearch.h"
#include "../../headers/DistanceMatrix.h"
#include "../../headers/Metaheuristics.h"
#include "../../headers/Timer.h"
#include "../../headers/Trace.h"

#include <stdio.h>
#include <stdlib.h>

// nearest-neighbour order on the penalised matrix (so it also works on sparse graphs)
static void nearestNeighbourOrder(const LocalSearch* s, unsigned int* path) {
    unsigned int n = s->n;
    for (unsigned int i = 0; i < n; i++) path[i] = i;
    for (unsigned int i = 1; i < n; i++) {
        unsigned int best = i;
        for (unsigned int j = i + 1; j < n; j++)
            if (DIST_AT(s->D, n, path[i - 1], path[j]) < DIST_AT(s->D, n, path[i - 1], path[best])) best = j;
        unsigned int c = path[best]; path[best] = path[i]; path[i] = c;
    }
}

// seconds <= 0: a fixed number of kicks, so that the result depends only on the seed
Tour* IteratedLocalSearch_FindTourTimed(const Graph* g, double seconds) {
    double start = TimerNow();
    unsigned int n = GraphGetNumVertices(g);
    if (n < 2) return NULL;
    if (n < 4) return NearestNeighbour_FindTour(g, 0); // at most one distinct tour

    LocalSearch* s = LocalSearchCreate(g);
    Tour* result = TourCreate(n);
    if (!s || !result) { LocalSearchDestroy(&s); TourDestroy(&result); return NULL; }

    nearestNeighbourOrder(s, result->path);
    double cost = LocalSearchSetTour(s, result->path);
    TraceEmit(s->tour, n, n, cost); // frame: starting tour
    cost -= LocalSearchDescend(s);
    TraceEmit(s->tour, n, n, cost); // frame: first local optimum

    for (unsigned long it = 0; !s->outOfMemory; it++) {
        if (seconds > 0.0 ? it % 64 == 0 && TimerNow() - start >= seconds : it >= (unsigned long)ILS_MULTIPLIER * n) break;
        LocalSearchCheckpoint(s);
        double delta = LocalSearchKick(s);
        delta -= LocalSearchDescend(s);
        if (delta > LS_EPS) { LocalSearchRollback(s); continue; }
        cost += delta;
        if (delta < -LS_EPS) TraceEmit(s->tour, n, n, cost); // frame: new best
    }

    result->cost = LocalSearchCost(s);
    if (s->outOfMemory || result->cost == DBL_MAX) {
        if (s->outOfMemory) fprintf(stderr, "Error: ILS ran out of memory.\n");
        else fprintf(stderr, "Warning: ILS found no valid tour (graph too sparse?).\n");
        TourDestroy(&result);
    } else {
        memcpy(result->path, s->tour, n * sizeof(unsigned int));
        result->path[n] = result->path[0];
    }
    LocalSearchDestroy(&s);
    return result;
}

Tour* IteratedLocalSearch_FindTour(const Graph* g) { return IteratedLocalSearch_FindTourTimed(g, 0.0); }
