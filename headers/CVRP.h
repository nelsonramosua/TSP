// CVRP.h - Capacitated Vehicle Routing Problem: several tours from one depot, each within a vehicle's capacity and, optionally, the customers' time windows.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// The number of vehicles is not limited: the solvers minimise total distance and use as many routes as that takes.

#ifndef _CVRP_H_
#define _CVRP_H_

#include "Graph.h"

#define CVRP_ITERATIONS 200000 // # of ruin & recreate steps
#define CVRP_MAX_REMOVED 15    // most customers removed in one step

typedef struct _CVRPInstance {
    const Graph* g;                 // complete, weighted
    const unsigned int* demand;     // per vertex (the depot's is ignored)
    unsigned int capacity;
    unsigned int depot;

    // Optional time windows (all NULL, or all set): service at v lasts service[v], and must start between ready[v] and due[v]; arriving early means waiting.
    // Vehicles leave the depot at ready[depot] or later and are back by due[depot].
    // Travel time equals distance, which must satisfy the triangle inequality.
    const double* ready;
    const double* due;
    const double* service;
} CVRPInstance;

typedef struct _CVRPSolution {
    unsigned int numRoutes;
    unsigned int* start;            // route r visits customers[start[r]] .. customers[start[r + 1] - 1]
    unsigned int* customers;        // all customers, route after route (the depot is implicit)
    double cost;
} CVRPSolution;

// Clarke & Wright's savings heuristic, in the setting it was invented for (1964).
CVRPSolution* CVRP_ClarkeWright(const CVRPInstance* in);

// Improves a savings solution by ruin & recreate under simulated annealing. Uses rand().
// seconds > 0 replaces the number of iterations by a time limit.
CVRPSolution* CVRP_RuinRecreate(const CVRPInstance* in, unsigned long iterations, double seconds);

void CVRPSolutionDestroy(CVRPSolution** p);

// 1 if every customer is visited exactly once, no route is over capacity or late, and cost matches the routes.
int CVRPSolutionInvariant(const CVRPInstance* in, const CVRPSolution* s);

#endif // _CVRP_H_