// common.c - what the test files share. See tests.h.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "tests.h"

int checks = 0, failures = 0;

int near(double a, double b) { return fabs(a - b) <= 1e-6 * (1.0 + fabs(a) + fabs(b)); }

const char* const KIND_NAMES[] = { "euclidean-int", "euclidean-real", "non-metric", "sparse" };

Graph* randomGraph(unsigned int n, Kind kind, unsigned int seed) {
    srand(seed);
    Graph* g = GraphCreate(n, 0, 1);
    double* x = malloc(2 * n * sizeof(double));
    for (unsigned int i = 0; i < 2 * n; i++) x[i] = rand() % 1000;
    for (unsigned int i = 0; i < n; i++)
        for (unsigned int j = i + 1; j < n; j++) {
            double d = hypot(x[2 * i] - x[2 * j], x[2 * i + 1] - x[2 * j + 1]);
            if (kind == EUCLIDEAN_INT) d = round(d);
            if (kind == NON_METRIC || kind == SPARSE) d = 1 + rand() % 100;
            if (kind == SPARSE && rand() % 100 < 45) continue;
            GraphAddWeightedEdge(g, i, j, d);
        }
    free(x);
    return g;
}

static double recomputedCost(const Graph* g, const Tour* t) {
    double cost = 0.0;
    for (unsigned int i = 0; i + 1 < t->numVertices; i++) {
        double w = GetEdgeWeight(g, t->path[i], t->path[i + 1]);
        if (w == DBL_MAX) return DBL_MAX;
        cost += w;
    }
    return cost;
}

double solve(const char* id, const Graph* g, const char* what) {
    const Algorithm* a = AlgorithmFind(id);
    CHECK(a != NULL, "%s", id);
    if (!a) return -1.0;
    Tour* t = a->solve(g);
    if (!t) return -1.0;
    CHECK(TourInvariant(t, GraphGetNumVertices(g)), "%s on %s", id, what);
    double cost = recomputedCost(g, t);
    CHECK(near(cost, t->cost), "%s on %s: reports %f, is %f", id, what, t->cost, cost);
    TourDestroy(&t);
    return cost;
}

TSPLIBInstance* load(const char* name) {
    char path[256];
    snprintf(path, sizeof(path), "instances/%s", name);
    TSPLIBInstance* in = TSPLIBRead(path);
    CHECK(in != NULL, "%s", path);
    return in;
}
