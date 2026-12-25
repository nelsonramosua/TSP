// ISPO.c - "ISPO" discrete Particle Swarm Optimization for TSP (Wang, Mu & Zhu, 2013).
//
// O(ISPO_PARTICLES * ISPO_ITERATIONS * N^2).
//
// Nelson Ramos, 124921.
//
// September, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// Based on: Xiaohua Wang, Aiqin Mu, Shisong Zhu, "ISPO: A New Way to Solve Traveling Salesman Problem", Intelligent Control and Automation, 2013 (SciRP).
//
// Despite the name, this is NOT the continuous "Intelligent Single Particle Optimizer" -- it is a DISCRETE PSO whose velocity is a "mobile sequence" of "mobile operators", plus a simulated-annealing neighbourhood step each iteration.
// The pieces (as far as the paper defines them):
//
//   * Mobile operator sv(node, k): move `node` k positions along the tour (k>0 back, k<0 forward).
//   * Mobile sequence: an ordered list of mobile operators = a particle's velocity.
//   * position update:  X <- X applied-with V            (apply the whole mobile sequence to the tour)
//   * velocity update:  V <- (w * V) ++ (c1*r1 * A) ++ (c2*r2 * B),
//        where A = difference(X -> pbest), B = difference(X -> gbest), "++" concatenates sequences, and "coeff * sequence" (Def. 6) RETAINS each operator with probability `coeff` (0..1).
//
// The paper leaves the "difference" operator informal; the natural construction is used here: the mobile operators that turn X into the target, i.e. for each target position t, move the node that belongs there into place (recording sv(node, t - currentIndex)).
// That is what buildDifference does.
//
// Verification note: the returned tour is a genuine permutation kept consistent throughout (every mobile operator is a permutation move), and its cost is recomputed from the distance matrix.

#include "../../TravelingSalesmanProblem.h"
#include "../../headers/DistanceMatrix.h"
#include "../../headers/LocalSearch.h"
#include "../../headers/Metaheuristics.h"

#include <stdio.h>
#include <stdlib.h>
#include <float.h>

// ---- mobile operators / mobile sequences -------------------------------------------------------

typedef struct { unsigned int node; int k; } MobileOp;              // move `node` by k positions
typedef struct { MobileOp* ops; unsigned int len, cap; } MobileSeq; // ordered list of operators (a velocity)

static int mseqInit(MobileSeq* s, unsigned int cap) {
    s->ops = malloc(cap * sizeof(MobileOp));
    s->len = 0; s->cap = cap;
    return s->ops != NULL;
}
static void mseqFree(MobileSeq* s) { free(s->ops); s->ops = NULL; s->len = s->cap = 0; }
static void mseqPush(MobileSeq* s, unsigned int node, int k) { if (s->len < s->cap) s->ops[s->len++] = (MobileOp){ node, k }; }

// moves `node` k positions in path[0..n-1] (remove & reinsert), clamped to the ends.
static void moveNode(unsigned int* path, unsigned int n, unsigned int node, int k) {
    if (k == 0) return;
    unsigned int i = 0;
    while (i < n && path[i] != node) i++;
    if (i == n) return; // not found (shouldn't happen)

    long t = (long)i + k;
    if (t < 0) t = 0;
    if (t > (long)n - 1) t = (long)n - 1;
    unsigned int target = (unsigned int)t;
    if (target == i) return;

    if (target > i) {                        // shift the gap left, node moves back
        for (unsigned int p = i; p < target; p++) path[p] = path[p + 1];
    } else {                                 // shift right, node moves forward
        for (unsigned int p = i; p > target; p--) path[p] = path[p - 1];
    }
    path[target] = node;
}

// applies every operator of `s` to path in order (the position-update "X applied-with V").
static void applySeq(unsigned int* path, unsigned int n, const MobileSeq* s) {
    for (unsigned int i = 0; i < s->len; i++) moveNode(path, n, s->ops[i].node, s->ops[i].k);
}

// out <- the mobile sequence that turns `from` into `to`. work is scratch of n uints.
static void buildDifference(const unsigned int* from, const unsigned int* to, unsigned int n,
                            MobileSeq* out, unsigned int* work) {
    out->len = 0;
    for (unsigned int i = 0; i < n; i++) work[i] = from[i];
    for (unsigned int t = 0; t < n; t++) {
        unsigned int node = to[t];
        unsigned int i = t;
        while (i < n && work[i] != node) i++; // node currently sits at index i (>= t, earlier ones are fixed)
        if (i == n) continue;
        if (i != t) {
            mseqPush(out, node, (int)t - (int)i);
            moveNode(work, n, node, (int)t - (int)i); // now `node` is at t; positions < t are settled
        }
    }
}

// appends each operator of `src` to `dst`, retaining it with probability `prob` (Def. 6 scaling).
static void appendScaled(MobileSeq* dst, const MobileSeq* src, double prob) {
    for (unsigned int i = 0; i < src->len; i++)
        if ((double)rand() / RAND_MAX < prob) mseqPush(dst, src->ops[i].node, src->ops[i].k);
}

// ---- tour helpers ------------------------------------------------------------------------------

static double tourCost(const double* D, unsigned int n, const unsigned int* path) {
    double c = 0.0;
    for (unsigned int i = 0; i < n; i++) {
        double w = DIST_AT(D, n, path[i], path[(i + 1) % n]);
        if (w == DBL_MAX) return DBL_MAX;
        c += w;
    }
    return c;
}

static void randomPermutation(unsigned int* path, unsigned int n) {
    for (unsigned int i = 0; i < n; i++) path[i] = i;
    for (unsigned int i = n; i > 1; i--) { // Fisher-Yates
        unsigned int j = (unsigned int)(rand() % (int)i);
        unsigned int tmp = path[i - 1]; path[i - 1] = path[j]; path[j] = tmp;
    }
}

// The paper's hybrid uses a simulated-annealing neighbourhood to intensify the swarm's best; here, that role is a full local search descent (stronger, and deterministic), which is what makes the method competitive -- plain discrete PSO drifts badly on larger tours.
// Drives `path` to a local optimum in place and returns its cost.
static double descend(LocalSearch* s, unsigned int* path) {
    LocalSearchSetTour(s, path);
    LocalSearchDescend(s);
    for (unsigned int i = 0; i < s->n; i++) path[i] = s->tour[i];
    return LocalSearchCost(s);
}

// ---- swarm -------------------------------------------------------------------------------------

typedef struct {
    unsigned int n;
    double* D;
    LocalSearch* search;
    unsigned int* X;        // particle positions: that of particle p starts at X[p * n]
    unsigned int* pbest;    // personal bests, likewise
    double* pbestCost;
    unsigned int* gbest;    // best tour of all
    double gbestCost;
    MobileSeq* V;           // per-particle velocities
    MobileSeq A, B, newV;   // reusable scratch sequences
    unsigned int* work;     // scratch for differences
} Swarm;

static void copyPath(unsigned int* to, const unsigned int* from, unsigned int n) { for (unsigned int i = 0; i < n; i++) to[i] = from[i]; }

static void destroySwarm(Swarm* s) {
    if (s->V) { for (unsigned int p = 0; p < ISPO_PARTICLES; p++) mseqFree(&s->V[p]); }
    mseqFree(&s->A); mseqFree(&s->B); mseqFree(&s->newV);
    LocalSearchDestroy(&s->search);
    free(s->D); free(s->X); free(s->pbest); free(s->pbestCost); free(s->gbest); free(s->V); free(s->work);
}

// returns 0 on failure (destroySwarm must be called all the same)
static int allocSwarm(Swarm* s, const Graph* g) {
    unsigned int n = GraphGetNumVertices(g);
    unsigned int vcap = 3 * n + 4; // velocity length is bounded (w<1 shrinks the old velocity each step)

    *s = (Swarm){ .n = n, .gbestCost = DBL_MAX };
    s->D = DistanceMatrixBuild(g);
    s->search = LocalSearchCreate(g);
    s->X = malloc((size_t)ISPO_PARTICLES * n * sizeof(unsigned int));
    s->pbest = malloc((size_t)ISPO_PARTICLES * n * sizeof(unsigned int));
    s->pbestCost = malloc(ISPO_PARTICLES * sizeof(double));
    s->gbest = malloc(n * sizeof(unsigned int));
    s->work = malloc(n * sizeof(unsigned int));
    s->V = calloc(ISPO_PARTICLES, sizeof(MobileSeq));
    if (!s->D || !s->search || !s->X || !s->pbest || !s->pbestCost || !s->gbest || !s->work || !s->V) return 0;

    for (unsigned int p = 0; p < ISPO_PARTICLES; p++) if (!mseqInit(&s->V[p], vcap)) return 0;
    return mseqInit(&s->A, n + 1) && mseqInit(&s->B, n + 1) && mseqInit(&s->newV, vcap);
}

// Empty velocities, pbest = self, gbest = best.
// The first particle is seeded with a Nearest-Neighbour tour rather than a random permutation, so gbest starts at least as good as NN and the swarm has a good basin to pull toward -- pure random init leaves discrete PSO drifting far from the optimum on larger instances.
// Just one: more collapses swarm diversity and hurts small instances.
static void initSwarm(Swarm* s, const Graph* g) {
    unsigned int n = s->n;
    for (unsigned int p = 0; p < ISPO_PARTICLES; p++) {
        unsigned int* xp = &s->X[(size_t)p * n];
        Tour* nn = p == 0 ? NearestNeighbour_FindTour(g, (unsigned int)(rand() % (int)n)) : NULL;
        if (nn) { copyPath(xp, nn->path, n); TourDestroy(&nn); }
        else randomPermutation(xp, n);

        s->pbestCost[p] = tourCost(s->D, n, xp);
        copyPath(&s->pbest[(size_t)p * n], xp, n);
        if (s->pbestCost[p] < s->gbestCost) { s->gbestCost = s->pbestCost[p]; copyPath(s->gbest, xp, n); }
    }
    s->gbestCost = descend(s->search, s->gbest); // start gbest at a local optimum
}

// moves particle p; w is its inertia
static void moveParticle(Swarm* s, unsigned int p, double w) {
    unsigned int n = s->n;
    unsigned int* xp = &s->X[(size_t)p * n];
    unsigned int* best = &s->pbest[(size_t)p * n];

    // new velocity = (w * old V) ++ (c1*r1 * (X->pbest)) ++ (c2*r2 * (X->gbest))
    buildDifference(xp, best, n, &s->A, s->work);
    buildDifference(xp, s->gbest, n, &s->B, s->work);
    s->newV.len = 0;
    appendScaled(&s->newV, &s->V[p], w);
    appendScaled(&s->newV, &s->A, ISPO_C1 * ((double)rand() / RAND_MAX));
    appendScaled(&s->newV, &s->B, ISPO_C2 * ((double)rand() / RAND_MAX));
    s->V[p].len = 0;
    appendScaled(&s->V[p], &s->newV, 1.0); // copy newV into V[p] (bounded by its capacity)

    // position update, then intensify to a local optimum (memetic step -- the paper's hybrid neighbourhood, applied per particle so the swarm searches over local optima rather than raw random tours that never rival gbest).
    applySeq(xp, n, &s->V[p]);
    double c = descend(s->search, xp);

    if (c < s->pbestCost[p]) { s->pbestCost[p] = c; copyPath(best, xp, n); }
    if (c < s->gbestCost) { s->gbestCost = c; copyPath(s->gbest, xp, n); }
}

// ------------------------------------------------------------------------------------------------

Tour* ISPO_FindTour(const Graph* g) {
    unsigned int n = GraphGetNumVertices(g);
    if (n < 2) return NULL;
    if (n < 4) return NearestNeighbour_FindTour(g, 0); // at most one distinct tour

    Swarm s;
    if (!allocSwarm(&s, g)) { destroySwarm(&s); return NULL; }
    initSwarm(&s, g);

    unsigned int stagnation = 0;
    for (unsigned int iter = 0; iter < ISPO_ITERATIONS; iter++) {
        double w = ISPO_W_MAX - (ISPO_W_MAX - ISPO_W_MIN) * ((double)iter / ISPO_ITERATIONS);
        double gPrev = s.gbestCost;

        for (unsigned int p = 0; p < ISPO_PARTICLES; p++) moveParticle(&s, p, w);

        // re-initialize velocities if gbest has stalled for m iterations (the paper's restart rule)
        if (s.gbestCost < gPrev - LS_EPS) stagnation = 0;
        else if (++stagnation >= ISPO_STAGNATION) { for (unsigned int p = 0; p < ISPO_PARTICLES; p++) s.V[p].len = 0; stagnation = 0; }
    }

    Tour* tour = NULL;
    if (s.gbestCost == DBL_MAX) fprintf(stderr, "Warning: ISPO found no valid tour (graph disconnected?).\n");
    else tour = TourCreate(n);
    if (tour) {
        copyPath(tour->path, s.gbest, n);
        tour->path[n] = tour->path[0];
        tour->cost = s.gbestCost;
    }
    destroySwarm(&s);
    return tour;
}
