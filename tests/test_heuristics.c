// test_heuristics.c - the bounds and the heuristics against the optimum, and every algorithm on the smallest graphs.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "tests.h"

void testHeuristics(void) {
    for (int kind = 0; kind < SPARSE; kind++) // complete graphs only
        for (unsigned int seed = 1; seed <= 6; seed++) {
            unsigned int n = 7 + seed;
            char what[96];
            snprintf(what, sizeof(what), "%s n=%u seed=%u", KIND_NAMES[kind], n, seed);
            Graph* g = randomGraph(n, (Kind)kind, seed);
            double optimum = solve("held-karp", g, what);
            double slack = 1e-6 * optimum;

            CHECK(LowerBound_MST(g) <= optimum + slack, "%s", what);
            CHECK(LowerBound_HeldKarp(g) <= optimum + slack, "%s", what);

            double seedCost = solve("nn", g, what);
            for (unsigned int i = 0; i < NUM_ALGORITHMS; i++) {
                const char* id = ALGORITHMS[i].id;
                if (ALGORITHMS[i].isExact || !strcmp(id, "ga")) continue; // ga: a few seconds each; see testRobustness
                double cost = solve(id, g, what);
                CHECK(cost >= optimum - slack, "%s on %s: %f beats the optimum %f", id, what, cost, optimum);
                if (!strcmp(id, "2opt") || !strcmp(id, "oropt") || !strcmp(id, "3opt") || !strcmp(id, "lk"))
                    CHECK(cost <= seedCost + slack, "%s on %s worsened its seed", id, what);
                if (!strcmp(id, "christofides") && kind != NON_METRIC)
                    CHECK(cost <= 1.5 * optimum + (kind == EUCLIDEAN_INT ? n : slack), "%s", what); // rounding may bend the triangle inequality slightly
            }
            GraphDestroy(&g);
        }
}

// every algorithm on the smallest graphs, where index arithmetic tends to break
void testRobustness(void) {
    for (unsigned int n = 3; n <= 7; n++) {
        Graph* g = randomGraph(n, EUCLIDEAN_INT, n);
        double optimum = solve("brute", g, "tiny");
        for (unsigned int i = 0; i < NUM_ALGORITHMS; i++) {
            if (!strcmp(ALGORITHMS[i].id, "ga") && n != 5) continue;
            double cost = solve(ALGORITHMS[i].id, g, "tiny");
            CHECK(cost >= optimum - 1e-6, "%s n=%u: %f vs %f", ALGORITHMS[i].id, n, cost, optimum);
            if (ALGORITHMS[i].isExact) CHECK(near(cost, optimum), "%s n=%u", ALGORITHMS[i].id, n);
        }
        GraphDestroy(&g);
    }

    // all cities in the same place
    Graph* g = GraphCreate(12, 0, 1);
    for (unsigned int i = 0; i < 12; i++) for (unsigned int j = i + 1; j < 12; j++) GraphAddWeightedEdge(g, i, j, 0.0);
    CHECK(solve("ils", g, "zero weights") == 0.0, "ils");
    CHECK(solve("bnb-1tree", g, "zero weights") == 0.0, "bnb-1tree");
    GraphDestroy(&g);

    // a star has no Hamiltonian cycle
    g = GraphCreate(6, 0, 1);
    for (unsigned int i = 1; i < 6; i++) GraphAddWeightedEdge(g, 0, i, 1.0);
    CHECK(solve("ils", g, "star") == -1.0, "ils");
    CHECK(solve("bnb-1tree", g, "star") == -1.0, "bnb-1tree");
    GraphDestroy(&g);
}
