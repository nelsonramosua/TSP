// test_local_search.c - the local search engine, and Iterated Local Search.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "tests.h"
#include "../headers/GraphFactory.h"
#include "../headers/LocalSearch.h"

void testILS(void) {
    // the local search's own accounting: what it says it gained, and undoing it
    for (unsigned int seed = 1; seed <= 60; seed++) {
        unsigned int n = 4 + seed;
        Graph* g = randomGraph(n, seed % 2 ? EUCLIDEAN_REAL : EUCLIDEAN_INT, seed);
        LocalSearch* s = LocalSearchCreate(g);
        unsigned int path[64], before[64];
        for (unsigned int i = 0; i < n; i++) path[i] = i;
        for (unsigned int i = n - 1; i > 0; i--) { unsigned int j = (unsigned int)rand() % (i + 1), c = path[i]; path[i] = path[j]; path[j] = c; }
        double cost = LocalSearchSetTour(s, path);
        cost -= LocalSearchDescend(s);
        CHECK(near(cost, LocalSearchCost(s)), "descend n=%u: says %f, is %f", n, cost, LocalSearchCost(s));
        memcpy(before, s->tour, n * sizeof(unsigned int));
        LocalSearchCheckpoint(s);
        double delta = LocalSearchKick(s);
        delta -= LocalSearchDescend(s);
        CHECK(near(cost + delta, LocalSearchCost(s)), "kick n=%u", n);
        LocalSearchRollback(s);
        CHECK(!memcmp(before, s->tour, n * sizeof(unsigned int)), "rollback n=%u", n);
        LocalSearchDestroy(&s);
        GraphDestroy(&g);
    }

    // small enough to know the optimum: with this many kicks ILS must find it
    for (int kind = 0; kind < SPARSE; kind++)
        for (unsigned int seed = 1; seed <= 6; seed++) {
            Graph* g = randomGraph(13, (Kind)kind, seed);
            double optimum = solve("held-karp", g, KIND_NAMES[kind]);
            srand(seed);
            CHECK(near(solve("ils", g, KIND_NAMES[kind]), optimum), "%s seed=%u", KIND_NAMES[kind], seed);
            GraphDestroy(&g);
        }

    // larger: within 2% of the published optimum, and never better than it
    NamedGraph* kroA100 = CreateKroA100Graph();
    NamedGraph* a280 = CreateA280Graph();
    for (unsigned int seed = 1; seed <= 3; seed++) {
        srand(seed);
        double cost = solve("ils", kroA100->g, "kroA100");
        CHECK(cost >= 21282 && cost <= 1.02 * 21282, "kroA100 seed=%u: %f", seed, cost);
        cost = solve("ils", a280->g, "a280");
        CHECK(cost >= 2579 && cost <= 1.02 * 2579, "a280 seed=%u: %f", seed, cost);
    }

    // same seed, same tour
    srand(7);
    Tour* a = IteratedLocalSearch_FindTour(kroA100->g);
    srand(7);
    Tour* b = IteratedLocalSearch_FindTour(kroA100->g);
    CHECK(a && b && !memcmp(a->path, b->path, 101 * sizeof(unsigned int)), "not reproducible");
    TourDestroy(&a); TourDestroy(&b);
    NamedGraphDestroy(&kroA100); NamedGraphDestroy(&a280);
}
