// CVRP.c - Clarke-Wright savings and ruin & recreate for the Capacitated VRP, with optional time windows.
//
// Savings: O(N^2 * log N). Ruin & recreate: O(N) per removed customer, per iteration.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// heuristics/ClarkeWright.c uses savings to build a single tour; here a merge must also fit in the vehicle, so several routes remain.
//
// Ruin & recreate then improves the solution: take out a few customers that are close together, put each one back where it is cheapest, and accept or reject the result as Simulated Annealing would.
// Neighbouring customers often sit in different routes, so this single move rearranges both within and between routes.
// "Blinks" (now and then ignoring a position) keep the greedy reinsertion from rebuilding the same solution every time.

// Time windows: for each customer in a route we keep the earliest time its service can start (given what comes before) and the latest it may start (given what comes after).
// With both, checking whether a customer fits at a position is O(1).

// Resources used:
// Clarke & Wright, "Scheduling of Vehicles from a Central Depot to a Number of Delivery Points" (1964).
// Schrimpf et al., "Record Breaking Optimization Results Using the Ruin and Recreate Principle" (2000).
// Christiaens & Vanden Berghe, "Slack Induction by String Removals for Vehicle Routing Problems" (2020) -- blinks.

#include "../../headers/CVRP.h"
#include "../../headers/DistanceMatrix.h"
#include "../../headers/Timer.h"
#include "../../headers/Trace.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLINK_RATE 0.01

// routes as rows of a matrix; an empty row is a free slot
typedef struct {
    unsigned int n;             // # vertices, which is also the row width and more than the # rows ever needed
    unsigned int* row;          // n*n
    unsigned int* length;
    unsigned int* load;
    unsigned int* routeOf;      // per customer; UINT_MAX while removed
    double* earliest;           // per customer, with time windows only
    double* latest;
    int late;                   // some route broke a time window (only possible if the triangle inequality fails)
    double cost;
} Plan;

typedef struct { unsigned int i, j; double saving; } Saving;

static double* checkedMatrix(const CVRPInstance* in) {
    unsigned int n = GraphGetNumVertices(in->g);
    if (n < 2 || in->depot >= n) { fprintf(stderr, "Error: CVRP needs a depot and at least one customer.\n"); return NULL; }
    for (unsigned int v = 0; v < n; v++)
        if (v != in->depot && in->demand[v] > in->capacity) {
            fprintf(stderr, "Error: customer %u demands more than a vehicle can carry.\n", v);
            return NULL;
        }
    if (in->ready && (!in->due || !in->service)) { fprintf(stderr, "Error: incomplete time windows.\n"); return NULL; }
    double* D = DistanceMatrixBuild(in->g);
    if (!D) return NULL;
    for (size_t i = 0; i < (size_t)n * n; i++)
        if (D[i] == DBL_MAX) { fprintf(stderr, "Error: CVRP needs a complete graph.\n"); free(D); return NULL; }
    for (unsigned int v = 0; in->ready && v < n; v++) {
        if (v == in->depot) continue;
        double start = fmax(in->ready[v], in->ready[in->depot] + DIST_AT(D, n, in->depot, v));
        if (start > in->due[v] || start + in->service[v] + DIST_AT(D, n, v, in->depot) > in->due[in->depot]) {
            fprintf(stderr, "Error: customer %u cannot be served within its time window.\n", v);
            free(D);
            return NULL;
        }
    }
    return D;
}

static int planInit(Plan* p, unsigned int n) {
    p->n = n;
    p->row = malloc((size_t)n * n * sizeof(unsigned int));
    p->length = calloc(n, sizeof(unsigned int));
    p->load = calloc(n, sizeof(unsigned int));
    p->routeOf = malloc(n * sizeof(unsigned int));
    p->earliest = calloc(n, sizeof(double));
    p->latest = calloc(n, sizeof(double));
    p->late = 0;
    p->cost = 0.0;
    return p->earliest && p->latest && p->row && p->length && p->load && p->routeOf;
}

static void planFree(Plan* p) { free(p->row); free(p->length); free(p->load); free(p->routeOf); free(p->earliest); free(p->latest); }

static unsigned int* planRow(const Plan* p, unsigned int r) { return p->row + (size_t)r * p->n; }

static void planCopy(Plan* dst, const Plan* src) {
    for (unsigned int r = 0; r < src->n; r++) memcpy(planRow(dst, r), planRow(src, r), src->length[r] * sizeof(unsigned int));
    memcpy(dst->length, src->length, src->n * sizeof(unsigned int));
    memcpy(dst->load, src->load, src->n * sizeof(unsigned int));
    memcpy(dst->routeOf, src->routeOf, src->n * sizeof(unsigned int));
    memcpy(dst->earliest, src->earliest, src->n * sizeof(double));
    memcpy(dst->latest, src->latest, src->n * sizeof(double));
    dst->late = src->late;
    dst->cost = src->cost;
}

// can this sequence of customers be served on time?
static int onTime(const CVRPInstance* in, const double* D, unsigned int n, const unsigned int* row, unsigned int length) {
    if (!in->ready) return 1;
    unsigned int prev = in->depot;
    double leave = in->ready[prev];
    for (unsigned int i = 0; i < length; i++) {
        double start = fmax(in->ready[row[i]], leave + DIST_AT(D, n, prev, row[i]));
        if (start > in->due[row[i]]) return 0;
        prev = row[i];
        leave = start + in->service[prev];
    }
    return leave + DIST_AT(D, n, prev, in->depot) <= in->due[in->depot];
}

// recomputes the times of route r after it changed
static void updateTimes(const CVRPInstance* in, const double* D, Plan* p, unsigned int r) {
    if (!in->ready) return;
    const unsigned int* row = planRow(p, r);
    unsigned int n = p->n, other = in->depot;
    double time = in->ready[other];
    for (unsigned int i = 0; i < p->length[r]; i++) {
        unsigned int c = row[i];
        p->earliest[c] = fmax(in->ready[c], time + DIST_AT(D, n, other, c));
        time = p->earliest[c] + in->service[c];
        other = c;
    }
    other = in->depot;
    time = in->due[other];
    for (unsigned int i = p->length[r]; i-- > 0;) {
        unsigned int c = row[i];
        p->latest[c] = fmin(in->due[c], time - DIST_AT(D, n, c, other) - in->service[c]);
        if (p->earliest[c] > p->latest[c] + 1e-9) p->late = 1;
        time = p->latest[c];
        other = c;
    }
}

// would c be on time between prev and next, without delaying next too much?
static int fitsInTime(const CVRPInstance* in, const double* D, const Plan* p, unsigned int prev, unsigned int c, unsigned int next) {
    if (!in->ready) return 1;
    double leave = prev == in->depot ? in->ready[prev] : p->earliest[prev] + in->service[prev];
    double start = fmax(in->ready[c], leave + DIST_AT(D, p->n, prev, c));
    double limit = next == in->depot ? in->due[next] : p->latest[next];
    return start <= in->due[c] && start + in->service[c] + DIST_AT(D, p->n, c, next) <= limit;
}

static double planCost(const Plan* p, const double* D, unsigned int depot) {
    double cost = 0.0;
    for (unsigned int r = 0; r < p->n; r++) {
        unsigned int prev = depot;
        for (unsigned int i = 0; i < p->length[r]; i++) { cost += DIST_AT(D, p->n, prev, planRow(p, r)[i]); prev = planRow(p, r)[i]; }
        cost += DIST_AT(D, p->n, prev, depot); // 0 for an empty route
    }
    return cost;
}

static CVRPSolution* planToSolution(const Plan* p, const double* D, unsigned int depot) {
    CVRPSolution* s = calloc(1, sizeof(CVRPSolution));
    if (!s) return NULL;
    s->start = malloc((p->n + 1) * sizeof(unsigned int));
    s->customers = malloc(p->n * sizeof(unsigned int));
    if (!s->start || !s->customers) { CVRPSolutionDestroy(&s); return NULL; }

    unsigned int count = 0;
    s->start[0] = 0;
    for (unsigned int r = 0; r < p->n; r++) {
        if (p->length[r] == 0) continue;
        memcpy(s->customers + count, planRow(p, r), p->length[r] * sizeof(unsigned int));
        count += p->length[r];
        s->start[++s->numRoutes] = count;
    }
    s->cost = planCost(p, D, depot);
    return s;
}

static int bySavingDescending(const void* a, const void* b) {
    const Saving* x = a;
    const Saving* y = b;
    if (x->saving != y->saving) return x->saving < y->saving ? 1 : -1;
    if (x->i != y->i) return x->i < y->i ? -1 : 1; // ties by id, so the result does not depend on qsort
    return (x->j > y->j) - (x->j < y->j);
}

static void reverse(unsigned int* a, unsigned int len) {
    for (unsigned int i = 0; i < len / 2; i++) { unsigned int t = a[i]; a[i] = a[len - 1 - i]; a[len - 1 - i] = t; }
}

// frame: the depot, then each route's customers followed by the depot (at most 2n vertices)
static void traceRoutes(Plan* p, unsigned int depot) {
    if (!TraceActive()) return;
    unsigned int* path = malloc(2 * (size_t)p->n * sizeof(unsigned int));
    if (!path) return;
    unsigned int count = 0;
    path[count++] = depot;
    for (unsigned int r = 0; r < p->n; r++) {
        if (!p->length[r]) continue;
        memcpy(path + count, planRow(p, r), p->length[r] * sizeof(unsigned int));
        count += p->length[r];
        path[count++] = depot;
    }
    TraceEmit(path, count, p->n, p->cost);
    free(path);
}

static int savings(const CVRPInstance* in, const double* D, Plan* p) {
    unsigned int n = p->n, depot = in->depot;
    Saving* list = malloc((size_t)n * n / 2 * sizeof(Saving));
    if (!list) return 0;

    // one route per customer...
    for (unsigned int v = 0; v < n; v++) {
        p->routeOf[v] = v == depot ? UINT_MAX : v;
        p->length[v] = v == depot ? 0 : 1;
        p->load[v] = v == depot ? 0 : in->demand[v];
        planRow(p, v)[0] = v;
    }

    size_t count = 0;
    for (unsigned int i = 0; i < n; i++)
        for (unsigned int j = i + 1; j < n; j++) {
            if (i == depot || j == depot) continue;
            double s = DIST_AT(D, n, depot, i) + DIST_AT(D, n, depot, j) - DIST_AT(D, n, i, j);
            if (s > 0.0) list[count++] = (Saving){ i, j, s };
        }
    if (count) qsort(list, count, sizeof(Saving), bySavingDescending);

    // ...merged end to end while the load fits
    for (size_t k = 0; k < count; k++) {
        unsigned int i = list[k].i, j = list[k].j, a = p->routeOf[i], b = p->routeOf[j];
        if (a == b || p->load[a] > in->capacity - p->load[b]) continue;
        unsigned int* ra = planRow(p, a);
        unsigned int* rb = planRow(p, b);
        unsigned int la = p->length[a], lb = p->length[b];
        if ((ra[0] != i && ra[la - 1] != i) || (rb[0] != j && rb[lb - 1] != j)) continue; // interior to its route
        if (ra[la - 1] != i) reverse(ra, la); // i must come last, j first
        if (rb[0] != j) reverse(rb, lb);
        memcpy(ra + la, rb, lb * sizeof(unsigned int));
        if (!onTime(in, D, n, ra, la + lb)) {
            reverse(ra, la + lb); // perhaps the other way round
            if (!onTime(in, D, n, ra, la + lb)) { // undo: b is untouched but for its direction
                reverse(ra, la + lb);
                if (!onTime(in, D, n, ra, la)) reverse(ra, la);
                if (!onTime(in, D, n, rb, lb)) reverse(rb, lb);
                continue;
            }
        }
        for (unsigned int x = 0; x < lb; x++) p->routeOf[rb[x]] = a;
        p->length[a] += lb; p->load[a] += p->load[b];
        p->length[b] = 0;   p->load[b] = 0;
        if (TraceActive()) { p->cost = planCost(p, D, depot); traceRoutes(p, depot); } // frame: two routes merged
    }
    free(list);
    for (unsigned int r = 0; r < n; r++) if (p->length[r]) updateTimes(in, D, p, r);
    p->cost = planCost(p, D, depot);
    return 1;
}

static double randomUnit(void) { return rand() / ((double)RAND_MAX + 1.0); }

static void removeCustomer(Plan* p, const double* D, const CVRPInstance* in, unsigned int c) {
    unsigned int depot = in->depot, r = p->routeOf[c], len = p->length[r], i = 0;
    unsigned int* row = planRow(p, r);
    while (row[i] != c) i++;
    unsigned int prev = i ? row[i - 1] : depot, next = i + 1 < len ? row[i + 1] : depot;
    p->cost += DIST_AT(D, p->n, prev, next) - DIST_AT(D, p->n, prev, c) - DIST_AT(D, p->n, c, next);
    memmove(row + i, row + i + 1, (len - i - 1) * sizeof(unsigned int));
    p->length[r]--;
    p->load[r] -= in->demand[c];
    p->routeOf[c] = UINT_MAX;
    updateTimes(in, D, p, r);
}

// cheapest feasible position over all routes, or a route of its own
static void insertCustomer(Plan* p, const double* D, const CVRPInstance* in, unsigned int c) {
    unsigned int n = p->n, depot = in->depot, bestRoute = UINT_MAX, bestAt = 0, empty = UINT_MAX;
    double best = DBL_MAX;
    for (unsigned int r = 0; r < n; r++) {
        if (p->length[r] == 0) { if (empty == UINT_MAX) empty = r; continue; }
        if (p->load[r] > in->capacity - in->demand[c]) continue;
        const unsigned int* row = planRow(p, r);
        unsigned int prev = depot;
        for (unsigned int i = 0; i <= p->length[r]; i++) {
            unsigned int next = i < p->length[r] ? row[i] : depot;
            double extra = DIST_AT(D, n, prev, c) + DIST_AT(D, n, c, next) - DIST_AT(D, n, prev, next);
            if (extra < best && fitsInTime(in, D, p, prev, c, next) && randomUnit() >= BLINK_RATE) { best = extra; bestRoute = r; bestAt = i; }
            prev = next;
        }
    }
    // there are n rows and at most n - 1 customers, so an empty row always exists when c is out
    double alone = 2.0 * DIST_AT(D, n, depot, c);
    if (alone < best) { best = alone; bestRoute = empty; bestAt = 0; }

    unsigned int* row = planRow(p, bestRoute);
    memmove(row + bestAt + 1, row + bestAt, (p->length[bestRoute] - bestAt) * sizeof(unsigned int));
    row[bestAt] = c;
    p->length[bestRoute]++;
    p->load[bestRoute] += in->demand[c];
    p->routeOf[c] = bestRoute;
    p->cost += best;
    updateTimes(in, D, p, bestRoute);
}

// nearest[v*n ..]: all vertices by distance from v (insertion sort per row; only done once)
static unsigned int* sortedNeighbours(const double* D, unsigned int n) {
    unsigned int* nearest = malloc((size_t)n * n * sizeof(unsigned int));
    if (!nearest) return NULL;
    for (unsigned int v = 0; v < n; v++) {
        unsigned int* row = nearest + (size_t)v * n;
        for (unsigned int u = 0; u < n; u++) {
            unsigned int i = u;
            while (i > 0 && DIST_AT(D, n, v, row[i - 1]) > DIST_AT(D, n, v, u)) { row[i] = row[i - 1]; i--; }
            row[i] = u;
        }
    }
    return nearest;
}

static void ruinRecreate(const CVRPInstance* in, const double* D, const unsigned int* nearest, Plan* cur, Plan* trial, Plan* best, unsigned long iterations, double seconds) {
    unsigned int n = cur->n, customers = n - 1;
    unsigned int maxRemoved = customers < CVRP_MAX_REMOVED ? customers : CVRP_MAX_REMOVED;
    unsigned int removed[CVRP_MAX_REMOVED];

    // temperatures relative to the average edge of the start solution
    double edge = cur->cost / customers;
    double T = 0.0, start = TimerNow();

    planCopy(trial, cur);
    for (unsigned long it = 0;; it++) {
        if (it % 64 == 0) {
            double progress = seconds > 0.0 ? (TimerNow() - start) / seconds : (double)it / (double)iterations;
            if (progress >= 1.0) break;
            T = 0.3 * edge * pow(0.01, progress);
        }
        unsigned int target = 1 + (unsigned int)rand() % maxRemoved, count = 0;
        unsigned int seed = (unsigned int)rand() % n;
        for (unsigned int k = 0; k < n && count < target; k++) {
            unsigned int c = nearest[(size_t)seed * n + k];
            if (c == in->depot) continue;
            removeCustomer(trial, D, in, c);
            removed[count++] = c;
        }

        // put them back in random order, or largest demand first (big ones are the hardest to fit)
        for (unsigned int i = count; i > 1; i--) {
            unsigned int j = (unsigned int)rand() % i, t = removed[i - 1];
            removed[i - 1] = removed[j]; removed[j] = t;
        }
        if (rand() % 2)
            for (unsigned int i = 1; i < count; i++) {
                unsigned int c = removed[i], j = i;
                while (j > 0 && in->demand[removed[j - 1]] < in->demand[c]) { removed[j] = removed[j - 1]; j--; }
                removed[j] = c;
            }
        for (unsigned int i = 0; i < count; i++) insertCustomer(trial, D, in, removed[i]);

        if (!trial->late && trial->cost < cur->cost - T * log(1.0 - randomUnit())) {
            planCopy(cur, trial);
            if (cur->cost < best->cost - 1e-9) { planCopy(best, cur); traceRoutes(best, in->depot); } // frame: new best
        } else planCopy(trial, cur);
    }
}

CVRPSolution* CVRP_ClarkeWright(const CVRPInstance* in) {
    double* D = checkedMatrix(in);
    if (!D) return NULL;
    Plan p;
    CVRPSolution* s = NULL;
    if (planInit(&p, GraphGetNumVertices(in->g)) && savings(in, D, &p)) s = planToSolution(&p, D, in->depot);
    planFree(&p);
    free(D);
    return s;
}

CVRPSolution* CVRP_RuinRecreate(const CVRPInstance* in, unsigned long iterations, double seconds) {
    double* D = checkedMatrix(in);
    if (!D) return NULL;
    unsigned int n = GraphGetNumVertices(in->g);
    unsigned int* nearest = sortedNeighbours(D, n);
    Plan cur, trial, best;
    int okCur = planInit(&cur, n), okTrial = planInit(&trial, n), okBest = planInit(&best, n);
    CVRPSolution* s = NULL;
    if (nearest && okCur && okTrial && okBest && savings(in, D, &cur)) {
        planCopy(&best, &cur);
        if (iterations || seconds > 0.0) ruinRecreate(in, D, nearest, &cur, &trial, &best, iterations, seconds);
        s = planToSolution(&best, D, in->depot);
    }
    planFree(&cur); planFree(&trial); planFree(&best);
    free(nearest);
    free(D);
    return s;
}

void CVRPSolutionDestroy(CVRPSolution** p) {
    if (!p || !*p) return;
    free((*p)->start); free((*p)->customers);
    free(*p);
    *p = NULL;
}

int CVRPSolutionInvariant(const CVRPInstance* in, const CVRPSolution* s) {
    if (!in || !s) return 0;
    unsigned int n = GraphGetNumVertices(in->g);
    if (s->start[0] != 0 || s->start[s->numRoutes] != n - 1) return 0;
    char* seen = calloc(n, 1);
    if (!seen) return 0;

    int ok = 1;
    double cost = 0.0;
    for (unsigned int r = 0; r < s->numRoutes && ok; r++) {
        unsigned long load = 0;
        unsigned int prev = in->depot;
        double leave = in->ready ? in->ready[prev] : 0.0;
        for (unsigned int i = s->start[r]; i < s->start[r + 1] && ok; i++) {
            unsigned int c = s->customers[i];
            if (c >= n || c == in->depot || seen[c]) { ok = 0; break; }
            seen[c] = 1;
            load += in->demand[c];
            double d = GetEdgeWeight(in->g, prev, c);
            cost += d;
            if (in->ready) {
                double arrive = fmax(in->ready[c], leave + d);
                if (arrive > in->due[c] + 1e-6) ok = 0;
                leave = arrive + in->service[c];
            }
            prev = c;
        }
        if (prev == in->depot || load > in->capacity) { ok = 0; break; } // empty or overloaded route
        double back = GetEdgeWeight(in->g, prev, in->depot);
        cost += back;
        if (in->ready && leave + back > in->due[in->depot] + 1e-6) ok = 0;
    }
    free(seen);
    return ok && fabs(cost - s->cost) <= 1e-6 * (1.0 + cost);
}