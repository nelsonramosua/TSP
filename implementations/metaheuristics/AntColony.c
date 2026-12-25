// AntColony.c - Implements the Ant Colony Optimization (ACO) metaheuristic for TSP.
//
// O(N^2 * iterations * ants) = O(N^3 * iterations).
//
// Nelson Ramos, 124921.
//
// November, 2025.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// Resources used:
// https://youtu.be/oXb2nC-e_EA?si=3G2oxIMb31RO8N8n
// https://www.researchgate.net/publication/324417976_Using_the_Bees_Algorithm_to_solve_a_stochastic_optimisation_problem

// Tune parameters in headers/Metaheuristics.h.

#include "../../TravelingSalesmanProblem.h"
#include "../../headers/DistanceMatrix.h"
#include "../../headers/Metaheuristics.h"
#include "../../headers/Trace.h"

#include <stdlib.h>
#include <math.h>
#include <float.h>
#include <string.h>

// Everything the ants share. Matrices are flat, n*n: entry (i, j) is at [i * n + j].
typedef struct {
    unsigned int n;         // cities, and also ants
    double* D;              // distances
    double* tau;            // pheromone level on each edge
    double* eta;            // desirability of each edge (1/distance)
    unsigned int* antTours; // ant k's tour starts at antTours[k * n]
    double* antCosts;
    int* visited;           // scratch, reset by each ant
    double* probs;          // scratch of selectNextCity
} Colony;

static Colony* createColony(const Graph* g);
static void destroyColony(Colony* c);
static void buildAntTour(Colony* c, unsigned int* antTour);
static void updatePheromones(Colony* c);
static unsigned int selectNextCity(Colony* c, unsigned int current);
static double tourCost(const Colony* c, const unsigned int* tour);

// Parameters are in Metaheuristics.h.
Tour* AntColony_FindTour(const Graph* g) {
    unsigned int numVertices = GraphGetNumVertices(g);
    if (numVertices < 2) return NULL;

    Tour* bestTour = TourCreate(numVertices);
    Colony* colony = createColony(g);
    if (!bestTour || !colony) { TourDestroy(&bestTour); destroyColony(colony); return NULL; }

    double bestCost = DBL_MAX;

    for (unsigned int iter = 0; iter < ACO_ITERATIONS; iter++) {
        for (unsigned int k = 0; k < numVertices; k++) {
            unsigned int* antTour = &colony->antTours[(size_t)k * numVertices];
            buildAntTour(colony, antTour);
            colony->antCosts[k] = tourCost(colony, antTour);

            // update best tour
            if (colony->antCosts[k] < bestCost) {
                bestCost = colony->antCosts[k];
                memcpy(bestTour->path, antTour, numVertices * sizeof(unsigned int));
            }
        }
        updatePheromones(colony);
        TraceEmit(bestTour->path, numVertices, numVertices, bestCost); // frame: best tour after this iteration
    }
    destroyColony(colony);

    bestTour->path[numVertices] = bestTour->path[0]; // close the cycle
    bestTour->cost = bestCost;
    return bestTour;
}

static Colony* createColony(const Graph* g) {
    Colony* c = calloc(1, sizeof(Colony));
    if (!c) return NULL;

    unsigned int n = c->n = GraphGetNumVertices(g);
    size_t nn = (size_t)n * n;
    c->D = DistanceMatrixBuild(g);
    c->tau = malloc(nn * sizeof(double));
    c->eta = malloc(nn * sizeof(double));
    c->antTours = malloc(nn * sizeof(unsigned int));
    c->antCosts = malloc(n * sizeof(double));
    c->visited = malloc(n * sizeof(int));
    c->probs = malloc(n * sizeof(double));
    if (!c->D || !c->tau || !c->eta || !c->antTours || !c->antCosts || !c->visited || !c->probs) { destroyColony(c); return NULL; }

    for (size_t e = 0; e < nn; e++) { // (the diagonal has distance 0, and is never used: an ant does not stay where it is)
        double w = c->D[e];
        c->tau[e] = 1.0;                                             // init uniform pheromone
        c->eta[e] = (w > 0.0 && w != DBL_MAX) ? 1.0 / w : 0.0; // heuristic = 1/distance (for minimization)
    }
    return c;
}

static void destroyColony(Colony* c) {
    if (!c) return;
    free(c->D); free(c->tau); free(c->eta); free(c->antTours); free(c->antCosts); free(c->visited); free(c->probs);
    free(c);
}

// one ant's tour, from a random city
static void buildAntTour(Colony* c, unsigned int* antTour) {
    for (unsigned int i = 0; i < c->n; i++) c->visited[i] = 0;

    unsigned int current = rand() % c->n;
    antTour[0] = current;
    c->visited[current] = 1;

    for (unsigned int step = 1; step < c->n; step++) {
        current = selectNextCity(c, current);
        antTour[step] = current;
        c->visited[current] = 1;
    }
}

// pheromones evaporate everywhere, and each ant leaves more along its tour the shorter it is
static void updatePheromones(Colony* c) {
    size_t n = c->n;
    for (size_t e = 0; e < n * n; e++) c->tau[e] *= (1.0 - ACO_RHO);

    for (size_t k = 0; k < n; k++) {
        const unsigned int* antTour = &c->antTours[k * n];
        double delta = ACO_Q / c->antCosts[k];

        for (size_t i = 0; i < n; i++) {
            unsigned int a = antTour[i];
            unsigned int b = antTour[(i + 1) % n];

            // deposit pheromones (undirected graph: deposit on both (u,v) and (v,u))
            c->tau[a * n + b] += delta;
            c->tau[b * n + a] += delta;
        }
    }
}

// picks an unvisited city at random, in proportion to pheromone^ACO_ALPHA * desirability^ACO_BETA
static unsigned int selectNextCity(Colony* c, unsigned int current) {
    unsigned int numVertices = c->n;
    const int* visited = c->visited;
    const double* tau = &c->tau[(size_t)current * numVertices];
    const double* eta = &c->eta[(size_t)current * numVertices];
    double* probs = c->probs;
    double sum = 0.0;

    for (unsigned int j = 0; j < numVertices; j++) {
        if (!visited[j]) { probs[j] = pow(tau[j], ACO_ALPHA) * pow(eta[j], ACO_BETA); sum += probs[j]; }
        else probs[j] = 0.0;
    }

    // if sum=0, it means no unvisited neighbors (shouldn't happen in a complete graph)
    // fallback? pick first unvisited vert.
    if (sum == 0.0) for (unsigned int j = 0; j < numVertices; j++) if (!visited[j]) return j;

    double r = ((double)rand() / RAND_MAX) * sum;
    double cumulative = 0.0;

    for (unsigned int j = 0; j < numVertices; j++) {
        cumulative += probs[j];
        // if rand value falls in current segment, select this vertex
        if (!visited[j] && cumulative >= r) return j;
    }

    // Fallback (should not happen)
    for (unsigned int j = 0; j < numVertices; j++) if (!visited[j]) return j;
    return 0; // return vertex 0 if all else fails...
}

static double tourCost(const Colony* c, const unsigned int* tour) {
    double cost = 0.0;
    for (unsigned int i = 0; i < c->n; i++) {
        double w = DIST_AT(c->D, c->n, tour[i], tour[(i + 1) % c->n]);
        if (w == DBL_MAX) return DBL_MAX; // invalid edge
        cost += w;
    }
    return cost;
}
