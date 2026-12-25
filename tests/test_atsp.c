// test_atsp.c - the asymmetric TSP.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "tests.h"

void testATSP(void) {
    for (unsigned int seed = 1; seed <= 40; seed++) {
        unsigned int n = 2 + seed % 10;
        srand(seed);
        Graph* g = GraphCreate(n, 1, 1);
        // every fourth instance lacks some arcs (but keeps the cycle 0, 1, ..., n-1)
        for (unsigned int i = 0; i < n; i++)
            for (unsigned int j = 0; j < n; j++)
                if (i != j && (seed % 4 || j == (i + 1) % n || rand() % 3)) GraphAddWeightedEdge(g, i, j, 1 + rand() % 100);
        double optimum = solve("held-karp", g, "atsp"), ils = solve("ils", g, "atsp");
        CHECK(near(ils, optimum), "atsp n=%u seed=%u: %f, optimum %f", n, seed, ils, optimum);
        GraphDestroy(&g);
    }

    static const struct { const char* file; double optimum; } known[] = { {"br17.atsp", 39}, {"ftv33.atsp", 1286}, {"ry48p.atsp", 14422} };
    for (size_t i = 0; i < 3; i++) {
        TSPLIBInstance* inst = load(known[i].file);
        if (!inst) continue;
        CHECK(inst->isAsymmetric && GraphIsDigraph(inst->graph->g), "%s", known[i].file);
        srand(1);
        double cost = solve("ils", inst->graph->g, known[i].file);
        CHECK(cost >= known[i].optimum && cost <= 1.02 * known[i].optimum, "%s: %f", known[i].file, cost);
        TSPLIBDestroy(&inst);
    }
}
