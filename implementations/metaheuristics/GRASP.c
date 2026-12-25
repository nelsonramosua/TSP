// GRASP.c - Greedy Randomized Adaptive Search Procedure for TSP.
//
// O(GRASP_ITERATIONS * (N^2 construction + local search)).
//
// Nelson Ramos, 124921.
//
// September, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// GRASP is a multi-start metaheuristic. Each restart does two things:
//   1. Construction: build a tour greedily but with randomness -- at each step, instead of always taking the nearest unvisited city, pick uniformly from a Restricted Candidate List (RCL) of the cities within GRASP_ALPHA of the best (value-based RCL).
//      ALPHA = 0 is pure greedy (deterministic Nearest Neighbour), ALPHA = 1 is a random tour.
//      In between gives varied but still-good starting tours.
//   2. Local search: improve that tour with Lin-Kernighan + Or-Opt moves.
//      The best tour over all restarts is returned.
//      The randomness in construction lets the many local searches land in different basins, so GRASP typically beats a single greedy-then-improve run.
//
// All restarts share ONE LocalSearch, so the candidate lists and the distance matrix are built only once.

// Resources used:
// https://en.wikipedia.org/wiki/Greedy_randomized_adaptive_search_procedure
// Feo & Resende, "Greedy Randomized Adaptive Search Procedures" (1995).

#include "../../TravelingSalesmanProblem.h"
#include "../../headers/LocalSearch.h"
#include "../../headers/DistanceMatrix.h"
#include "../../headers/Metaheuristics.h"
#include "../../headers/Trace.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

// One randomized-greedy nearest-neighbour construction into path[0..n-1]; visited and rcl are scratch.
static void constructRandomizedGreedy(const LocalSearch* s, unsigned int* path, int* visited, unsigned int* rcl) {
    const double* D = s->D;
    unsigned int n = s->n;
    for (unsigned int v = 0; v < n; v++) visited[v] = 0;

    unsigned int current = (unsigned int)(rand() % (int)n);
    path[0] = current;
    visited[current] = 1;

    for (unsigned int step = 1; step < n; step++) {
        // range of edge costs from `current` to the unvisited cities
        double cmin = DBL_MAX, cmax = -1.0;
        for (unsigned int v = 0; v < n; v++) {
            if (visited[v]) continue;
            double w = DIST_AT(D, n, current, v);
            if (w >= s->penalty) continue; // no such edge
            if (w < cmin) cmin = w;
            if (w > cmax) cmax = w;
        }

        unsigned int rclCount = 0;
        if (cmin == DBL_MAX) {
            // no reachable unvisited city (disconnected graph): take any unvisited
            for (unsigned int v = 0; v < n; v++) if (!visited[v]) rcl[rclCount++] = v;
        } else {
            double threshold = cmin + GRASP_ALPHA * (cmax - cmin);
            for (unsigned int v = 0; v < n; v++) {
                if (visited[v]) continue;
                double w = DIST_AT(D, n, current, v);
                if (w < s->penalty && w <= threshold) rcl[rclCount++] = v;
            }
        }

        unsigned int next = rcl[rand() % (int)rclCount]; // rclCount >= 1 always
        path[step] = next;
        visited[next] = 1;
        current = next;
    }
}

Tour* GRASP_FindTour(const Graph* g) {
    unsigned int n = GraphGetNumVertices(g);
    if (n < 2) return NULL;
    if (n < 4) return NearestNeighbour_FindTour(g, 0); // at most one distinct tour

    LocalSearch* s = LocalSearchCreate(g);
    Tour* tour = TourCreate(n);
    unsigned int* path = malloc(n * sizeof(unsigned int));
    unsigned int* rcl = malloc(n * sizeof(unsigned int));
    int* visited = malloc(n * sizeof(int));
    if (!s || !tour || !path || !rcl || !visited) {
        LocalSearchDestroy(&s); TourDestroy(&tour); free(path); free(rcl); free(visited);
        return NULL;
    }

    tour->cost = DBL_MAX;
    for (unsigned int iter = 0; iter < GRASP_ITERATIONS; iter++) {
        constructRandomizedGreedy(s, path, visited, rcl);
        LocalSearchSetTour(s, path);
        LocalSearchDescend(s);

        double cost = LocalSearchCost(s);
        if (cost < tour->cost) {
            tour->cost = cost;
            memcpy(tour->path, s->tour, n * sizeof(unsigned int));
            tour->path[n] = tour->path[0]; // close the cycle
        }
        if (cost != DBL_MAX) TraceEmit(s->tour, n, n, cost); // frame: this restart's local optimum
    }

    if (tour->cost == DBL_MAX) {
        fprintf(stderr, "Warning: GRASP found no valid tour (graph disconnected?).\n");
        TourDestroy(&tour);
    }

    LocalSearchDestroy(&s);
    free(path); free(rcl); free(visited);
    return tour;
}
