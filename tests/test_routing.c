// test_routing.c - vehicle routing (CVRP) and time windows (VRPTW), against brute force and published optima.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "tests.h"
#include "../headers/CVRP.h"

// optimal CVRP cost by dynamic programming over customer subsets
static double bruteForceCVRP(const CVRPInstance* in) {
    unsigned int n = GraphGetNumVertices(in->g), m = n - 1; // depot must be 0
    size_t sets = (size_t)1 << m;
    double* path = malloc(sets * m * sizeof(double)); // cheapest depot -> ... -> last over exactly this set
    double* route = malloc(sets * sizeof(double));
    double* best = malloc(sets * sizeof(double));
    best[0] = 0.0;
    for (size_t set = 1; set < sets; set++) {
        unsigned int total = 0;
        route[set] = DBL_MAX;
        for (unsigned int last = 0; last < m; last++) {
            double* p = &path[set * m + last];
            *p = DBL_MAX;
            if (!(set >> last & 1)) continue;
            total += in->demand[last + 1];
            size_t rest = set & ~((size_t)1 << last);
            if (!rest) *p = GetEdgeWeight(in->g, 0, last + 1);
            for (unsigned int k = 0; k < m; k++)
                if (rest >> k & 1) *p = fmin(*p, path[rest * m + k] + GetEdgeWeight(in->g, k + 1, last + 1));
            route[set] = fmin(route[set], *p + GetEdgeWeight(in->g, last + 1, 0));
        }
        if (total > in->capacity) route[set] = DBL_MAX;
        best[set] = DBL_MAX;
        for (size_t sub = set; sub; sub = (sub - 1) & set)
            if (route[sub] != DBL_MAX && best[set ^ sub] != DBL_MAX) best[set] = fmin(best[set], route[sub] + best[set ^ sub]);
    }
    double result = best[sets - 1];
    free(path); free(route); free(best);
    return result;
}

// cheapest way to finish a route that is at `last`, free to leave at `time`, visiting exactly the customers in `rest`
static double cheapestOnTime(const CVRPInstance* in, unsigned int last, double time, unsigned int rest) {
    if (!rest) {
        double back = GetEdgeWeight(in->g, last, 0);
        return time + back <= in->due[0] ? back : DBL_MAX;
    }
    double best = DBL_MAX;
    for (unsigned int c = 1; rest >> (c - 1); c++) {
        if (!(rest >> (c - 1) & 1)) continue;
        double d = GetEdgeWeight(in->g, last, c), start = fmax(in->ready[c], time + d);
        if (start > in->due[c]) continue;
        double tail = cheapestOnTime(in, c, start + in->service[c], rest & ~(1U << (c - 1)));
        if (tail != DBL_MAX) best = fmin(best, d + tail);
    }
    return best;
}

void testVRPTW(void) {
    for (unsigned int seed = 1; seed <= 12; seed++) {
        unsigned int n = 3 + seed % 6;
        Graph* g = randomGraph(n, EUCLIDEAN_REAL, seed);
        double far = 0.0;
        for (unsigned int i = 1; i < n; i++) far = fmax(far, GetEdgeWeight(g, 0, i));
        unsigned int demand[16];
        double ready[16], due[16], service[16];
        ready[0] = service[0] = 0.0; due[0] = 6.0 * far; demand[0] = 0;
        for (unsigned int i = 1; i < n; i++) {
            demand[i] = 1 + rand() % 10;
            service[i] = 0.1 * far * (rand() % 3);
            ready[i] = far * (rand() % 30) / 10.0;
            due[i] = fmax(ready[i], GetEdgeWeight(g, 0, i)) + far * (rand() % 10) / 10.0;
        }
        CVRPInstance in = { .g = g, .demand = demand, .capacity = 25, .ready = ready, .due = due, .service = service };

        // cheapest partition of the customers into routes
        unsigned int sets = 1U << (n - 1);
        double best[256];
        best[0] = 0.0;
        for (unsigned int set = 1; set < sets; set++) {
            best[set] = DBL_MAX;
            for (unsigned int sub = set; sub; sub = (sub - 1) & set) {
                unsigned int total = 0;
                for (unsigned int i = 1; i < n; i++) if (sub >> (i - 1) & 1) total += demand[i];
                if (total > in.capacity || best[set ^ sub] == DBL_MAX) continue;
                double route = cheapestOnTime(&in, 0, 0.0, sub);
                if (route != DBL_MAX) best[set] = fmin(best[set], route + best[set ^ sub]);
            }
        }
        CVRPSolution* savings = CVRP_ClarkeWright(&in);
        CVRPSolution* rr = CVRP_RuinRecreate(&in, 20000, 0);
        CHECK(CVRPSolutionInvariant(&in, savings) && savings->cost >= best[sets - 1] - 1e-6, "vrptw savings seed=%u", seed);
        CHECK(CVRPSolutionInvariant(&in, rr) && near(rr->cost, best[sets - 1]), "vrptw seed=%u: %f, optimum %f", seed, rr ? rr->cost : -1, best[sets - 1]);
        CVRPSolutionDestroy(&savings); CVRPSolutionDestroy(&rr);

        // cppcheck-suppress unreadVariable
        due[1] = ready[1] = 0.0; // cannot be reached in time
        CHECK(CVRP_ClarkeWright(&in) == NULL, "impossible time window accepted");
        GraphDestroy(&g);
    }

    TSPLIBInstance* inst = SolomonRead("instances/C101.txt");
    CHECK(inst != NULL && inst->dimension == 101 && inst->capacity == 200, "C101");
    if (inst) {
        CVRPInstance in = { inst->graph->g, inst->demand, inst->capacity, inst->depot, inst->ready, inst->due, inst->service };
        srand(1);
        CVRPSolution* s = CVRP_RuinRecreate(&in, 50000, 0);
        CHECK(CVRPSolutionInvariant(&in, s) && s->cost > 828.93 && s->cost < 1.02 * 828.94, "C101: %f", s ? s->cost : -1);
        CVRPSolutionDestroy(&s);
        TSPLIBDestroy(&inst);
    }
    CHECK(SolomonRead("README.md") == NULL && SolomonRead("instances/gr17.tsp") == NULL, "not a Solomon file");
}

void testCVRP(void) {
    for (unsigned int seed = 1; seed <= 10; seed++) {
        unsigned int n = 2 + seed % 9;
        Graph* g = randomGraph(n, EUCLIDEAN_REAL, seed);
        unsigned int demand[16];
        for (unsigned int i = 0; i < n; i++) demand[i] = 1 + rand() % 10;
        CVRPInstance in = { .g = g, .demand = demand, .capacity = 10 + seed };
        double optimum = bruteForceCVRP(&in);
        CVRPSolution* savings = CVRP_ClarkeWright(&in);
        CVRPSolution* rr = CVRP_RuinRecreate(&in, 20000, 0);
        CHECK(CVRPSolutionInvariant(&in, savings) && savings->cost >= optimum - 1e-6, "savings seed=%u", seed);
        CHECK(CVRPSolutionInvariant(&in, rr) && near(rr->cost, optimum), "ruin & recreate seed=%u: %f, optimum %f", seed, rr ? rr->cost : -1, optimum);
        CVRPSolutionDestroy(&savings); CVRPSolutionDestroy(&rr);

        // cppcheck-suppress unreadVariable
        demand[n - 1] = in.capacity + 1; // cannot be served
        CHECK(CVRP_ClarkeWright(&in) == NULL && CVRP_RuinRecreate(&in, 10, 0) == NULL, "overweight customer accepted");
        GraphDestroy(&g);
    }

    static const struct { const char* file; double optimum; } known[] = { {"E-n22-k4.vrp", 375}, {"A-n32-k5.vrp", 784} };
    for (size_t i = 0; i < 2; i++) {
        TSPLIBInstance* inst = load(known[i].file);
        if (!inst) continue;
        CHECK(inst->demand && inst->capacity && inst->depot == 0, "%s", known[i].file);
        CVRPInstance in = { .g = inst->graph->g, .demand = inst->demand, .capacity = inst->capacity, .depot = inst->depot };
        srand(1);
        CVRPSolution* s = CVRP_RuinRecreate(&in, CVRP_ITERATIONS, 0);
        CHECK(CVRPSolutionInvariant(&in, s) && s->cost >= known[i].optimum && s->cost <= 1.02 * known[i].optimum, "%s: %f", known[i].file, s ? s->cost : -1);
        CVRPSolutionDestroy(&s);
        TSPLIBDestroy(&inst);
    }
}
