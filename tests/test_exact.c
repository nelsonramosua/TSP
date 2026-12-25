// test_exact.c - the exact methods agree with each other, and find the published optima.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "tests.h"

void testExact(void) {
    // three independent methods must agree, on every kind of graph
    for (int kind = 0; kind < NUM_KINDS; kind++)
        for (unsigned int n = 4; n <= 9; n++)
            for (unsigned int seed = 1; seed <= 12; seed++) {
                char what[96];
                snprintf(what, sizeof(what), "%s n=%u seed=%u", KIND_NAMES[kind], n, seed);
                Graph* g = randomGraph(n, (Kind)kind, seed);
                double expected = solve("held-karp", g, what);
                CHECK(near(solve("brute-pruned", g, what), expected), "%s", what);
                CHECK(near(solve("bnb", g, what), expected), "%s", what);
                CHECK(near(solve("bnb-1tree", g, what), expected), "%s", what);
                CHECK(near(solve("bnc", g, what), expected), "%s", what);
                if (n <= 8) CHECK(near(solve("brute", g, what), expected), "%s", what);
                GraphDestroy(&g);
            }

    for (int kind = 0; kind < NUM_KINDS; kind++)
        for (unsigned int seed = 1; seed <= 4; seed++) {
            Graph* g = randomGraph(14, (Kind)kind, seed);
            CHECK(near(solve("bnb-1tree", g, KIND_NAMES[kind]), solve("held-karp", g, KIND_NAMES[kind])), "%s n=14 seed=%u", KIND_NAMES[kind], seed);
            GraphDestroy(&g);
        }
    for (int kind = 0; kind < NUM_KINDS; kind++)
        for (unsigned int seed = 1; seed <= 6; seed++) {
            Graph* g = randomGraph(20 + 2 * seed, (Kind)kind, seed);
            CHECK(near(solve("bnc", g, KIND_NAMES[kind]), solve("bnb-1tree", g, KIND_NAMES[kind])), "%s n=%u seed=%u", KIND_NAMES[kind], 20 + 2 * seed, seed);
            GraphDestroy(&g);
        }

    // published optima
    static const struct { const char* file; double optimum; } known[] = {
        {"gr17.tsp", 2085}, {"ulysses16.tsp", 6859}, {"gr21.tsp", 2707}, {"att48.tsp", 10628}, {"berlin52.tsp", 7542}, {"brazil58.tsp", 25395}
    };
    for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
        TSPLIBInstance* in = load(known[i].file);
        if (!in) continue;
        CHECK(solve("bnb-1tree", in->graph->g, known[i].file) == known[i].optimum, "%s", known[i].file);
        CHECK(solve("bnc", in->graph->g, known[i].file) == known[i].optimum, "%s", known[i].file);
        TSPLIBDestroy(&in);
    }
}
