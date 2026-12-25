// run_tests.c - automated tests.
// Usage: run_tests <group> (see main); `make -j test` runs every group.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// Mostly properties that must hold on ANY instance (exact methods agree, bounds <= optimum <= heuristics, tracked cost == recomputed cost), checked on fixed-seed random graphs, plus published TSPLIB / CVRPLIB optima.
// Algorithms print progress to stdout, which is silenced here; test reports go to stderr.

#include "../TravelingSalesmanProblem.h"
#include "../headers/AlgorithmRegistry.h"
#include "../headers/ATSP.h"
#include "../headers/CVRP.h"
#include "../headers/GraphFactory.h"
#include "../headers/LocalSearch.h"
#include "../headers/Timer.h"
#include "../headers/TSPLIB.h"

#include <math.h>
#include <sys/wait.h>
#include <unistd.h>

static int checks = 0, failures = 0;

#define CHECK(cond, ...) do { \
        checks++; \
        if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s -- ", __FILE__, __LINE__, #cond); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } \
    } while (0)

static int near(double a, double b) { return fabs(a - b) <= 1e-6 * (1.0 + fabs(a) + fabs(b)); }

// ---------------------------------------------------------------- instances

typedef enum { EUCLIDEAN_INT, EUCLIDEAN_REAL, NON_METRIC, SPARSE, NUM_KINDS } Kind;
static const char* const KIND_NAMES[] = { "euclidean-int", "euclidean-real", "non-metric", "sparse" };

static Graph* randomGraph(unsigned int n, Kind kind, unsigned int seed) {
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

// runs an algorithm, checks the tour, and returns its cost (-1 if it found none)
static double solve(const char* id, const Graph* g, const char* what) {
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

static TSPLIBInstance* load(const char* name) {
    char path[256];
    snprintf(path, sizeof(path), "instances/%s", name);
    TSPLIBInstance* in = TSPLIBRead(path);
    CHECK(in != NULL, "%s", path);
    return in;
}

// ---------------------------------------------------------------- groups

static void testExact(void) {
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

static void testHeuristics(void) {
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
static void testRobustness(void) {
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

static void testILS(void) {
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

static TSPLIBInstance* parseText(const char* text) {
    char path[] = "/tmp/tsp_test_XXXXXX";
    int fd = mkstemp(path);
    if (fd < 0) { CHECK(0, "mkstemp"); return NULL; }
    FILE* f = fdopen(fd, "w");
    fputs(text, f);
    fclose(f);
    TSPLIBInstance* in = TSPLIBRead(path);
    unlink(path);
    return in;
}

static void expectMatrix(const char* format, const char* numbers) {
    char text[512];
    snprintf(text, sizeof(text), "NAME: t\nTYPE: TSP\nDIMENSION: 4\nEDGE_WEIGHT_TYPE: EXPLICIT\nEDGE_WEIGHT_FORMAT: %s\nEDGE_WEIGHT_SECTION\n%s\nEOF\n", format, numbers);
    TSPLIBInstance* in = parseText(text);
    CHECK(in != NULL, "%s", format);
    if (!in) return;
    static const double expected[4][4] = { {0, 1, 2, 3}, {1, 0, 4, 5}, {2, 4, 0, 6}, {3, 5, 6, 0} };
    for (unsigned int i = 0; i < 4; i++)
        for (unsigned int j = 0; j < 4; j++)
            if (i != j) CHECK(GetEdgeWeight(in->graph->g, i, j) == expected[i][j], "%s (%u,%u)", format, i, j);
    TSPLIBDestroy(&in);
}

static void expectDistance(const char* type, double expected) {
    char text[512];
    snprintf(text, sizeof(text), "NAME : t\r\nTYPE : TSP\r\nDIMENSION : 3\r\nEDGE_WEIGHT_TYPE : %s\r\nNODE_COORD_SECTION\r\n1 0 0\r\n2 3.2 4.1\r\n3 1e1 0\r\nEOF\r\n", type);
    TSPLIBInstance* in = parseText(text);
    CHECK(in != NULL, "%s", type);
    if (!in) return;
    CHECK(GetEdgeWeight(in->graph->g, 0, 1) == expected, "%s: %f", type, GetEdgeWeight(in->graph->g, 0, 1));
    CHECK(in->x && in->x[2] == 10.0, "%s", type);
    TSPLIBDestroy(&in);
}

static void testParser(void) {
    expectMatrix("FULL_MATRIX", "0 1 2 3\n1 0 4 5\n2 4 0 6\n3 5 6 0");
    expectMatrix("UPPER_ROW", "1 2 3 4 5 6");
    expectMatrix("LOWER_ROW", "1 2 4 3 5 6");
    expectMatrix("UPPER_DIAG_ROW", "0 1 2 3 0 4 5 0 6 0");
    expectMatrix("LOWER_DIAG_ROW", "0 1 0 2 4 0\n3 5 6 0");

    expectDistance("EUC_2D", 5);  // 5.201
    expectDistance("CEIL_2D", 6);
    expectDistance("MAN_2D", 7);  // 7.3
    expectDistance("MAX_2D", 4);
    expectDistance("ATT", 2);     // sqrt(27.05 / 10) = 1.64

    // GEO, ATT and the real files are covered by their published optima in testExact

#define HEAD "NAME: t\nTYPE: TSP\nDIMENSION: 3\nEDGE_WEIGHT_TYPE: EUC_2D\n"
#define MATRIX "NAME: t\nTYPE: TSP\nDIMENSION: 3\nEDGE_WEIGHT_TYPE: EXPLICIT\nEDGE_WEIGHT_FORMAT: "
    static const char* const malformed[] = {
        "", "garbage\n", HEAD, HEAD "NODE_COORD_SECTION\n1 0 0\n2 1 1\nEOF\n",               // truncated
        HEAD "NODE_COORD_SECTION\n1 0 0\n2 1 1\n2 2 2\nEOF\n",                               // duplicate id
        HEAD "NODE_COORD_SECTION\n1 0 0\n2 1 1\n4 2 2\nEOF\n",                               // id out of range
        HEAD "NODE_COORD_SECTION\n1 0 0\n2 nan 1\n3 2 2\nEOF\n",
        HEAD "NODE_COORD_SECTION\n1 0 0\n2 1e308 1\n3 2 2\nEOF\n",                           // the distance overflows
        HEAD "NODE_COORD_SECTION\n1 0 0\n2 1 1\n3 2 2\nNODE_COORD_SECTION\n1 0 0\n2 1 1\n3 2 2\nEOF\n",
        "NODE_COORD_SECTION\n1 0 0\n",                                                       // before DIMENSION
        "DIMENSION: -5\n", "DIMENSION: 99999999\n", "DIMENSION: 3\nDIMENSION: 9\n",
        "TYPE: TSP\nDIMENSION: 3\nEDGE_WEIGHT_TYPE: XRAY1\n",
        MATRIX "FULL_MATRIX\nEDGE_WEIGHT_SECTION\n0 1 2\n9 0 3\n2 3 0\nEOF\n",               // asymmetric
        MATRIX "UPPER_ROW\nEDGE_WEIGHT_SECTION\n1 -2 3\nEOF\n",
        "TYPE: ATSP\nDIMENSION: 3\nEDGE_WEIGHT_TYPE: EXPLICIT\nEDGE_WEIGHT_FORMAT: UPPER_ROW\nEDGE_WEIGHT_SECTION\n1 2 3\nEOF\n",
        MATRIX "UPPER_ROW\nEDGE_WEIGHT_SECTION\n1 2\nEOF\n",
        HEAD "CAPACITY: 5\nNODE_COORD_SECTION\n1 0 0\n2 1 1\n3 2 2\nEOF\n",                  // capacity without demands
    };
    for (size_t i = 0; i < sizeof(malformed) / sizeof(malformed[0]); i++) {
        TSPLIBInstance* in = parseText(malformed[i]);
        CHECK(in == NULL, "malformed file %zu was accepted", i);
        TSPLIBDestroy(&in);
    }
    CHECK(TSPLIBRead("instances/does-not-exist.tsp") == NULL, "missing file");
}

static void testATSP(void) {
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

static void testVRPTW(void) {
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

static void testCVRP(void) {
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

// runs the command line tool; returns its exit status and captures stdout
static int runCli(const char* args, char* out, size_t size) {
    const char* binary = getenv("TSP_BIN");
    char command[512];
    snprintf(command, sizeof(command), "%s %s 2>/dev/null", binary ? binary : "./TSP", args);
    FILE* p = popen(command, "r");
    if (!p) return -1;
    size_t len = fread(out, 1, size - 1, p);
    out[len] = '\0';
    int status = pclose(p);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void testCli(void) {
    char out[8192], again[8192];
    // 2opt prints progress to stdout, which must not leak into the CSV
    CHECK(runCli("-f instances/gr17.tsp -a 2opt,ils,bnb-1tree -r 3 -s 5 --csv", out, sizeof(out)) == 0, "csv run");
    unsigned int lines = 0;
    for (const char* c = out; *c; c++) lines += *c == '\n';
    CHECK(lines == 1 + 1 + 1 + 3, "%u lines:\n%s", lines, out);
    CHECK(!strncmp(out, "instance,n,algorithm,run,seed,cost,gap_percent,seconds\ngr17,17,bnb-1tree,0,5,2085.000000,0.000,", 95), "%s", out);
    CHECK(strstr(out, "gr17,17,ils,2,7,") != NULL, "%s", out);

    // same seed: same everything but the time, which is the last column
    CHECK(runCli("-n 60 -a sa,grasp,ils -s 3 --csv", out, sizeof(out)) == 0 && runCli("-n 60 -a sa,grasp,ils -s 3 --csv", again, sizeof(again)) == 0, "random run");
    char* saveA;
    char* saveB;
    strtok_r(out, "\n", &saveA); // skip the header
    strtok_r(again, "\n", &saveB);
    // cppcheck-suppress constVariablePointer
    char* a = strtok_r(NULL, "\n", &saveA);
    // cppcheck-suppress constVariablePointer
    char* b = strtok_r(NULL, "\n", &saveB);
    unsigned int rows = 0;
    for (; a && b; a = strtok_r(NULL, "\n", &saveA), b = strtok_r(NULL, "\n", &saveB), rows++) {
        *strrchr(a, ',') = '\0'; *strrchr(b, ',') = '\0';
        CHECK(!strcmp(a, b), "'%s' vs '%s'", a, b);
    }
    CHECK(rows == 3, "%u rows", rows);

    // the same rows in the same order, however many processes compute them
    const char* const serial = "-n 40 -a nn,grasp,ils,bnb-1tree -r 4 --csv | cut -d, -f1-7";
    CHECK(runCli(serial, out, sizeof(out)) == 0 && runCli("-j 3 -n 40 -a nn,grasp,ils,bnb-1tree -r 4 --csv | cut -d, -f1-7", again, sizeof(again)) == 0 && !strcmp(out, again), "parallel:\n%s\n%s", out, again);
    CHECK(strstr(out, ",ils,3,4,") != NULL, "%s", out);

    double start = TimerNow();
    CHECK(runCli("-n 50 -a grasp,ils --time 0.5 -j 2 --csv", out, sizeof(out)) == 0, "time limit");
    double elapsed = TimerNow() - start;
    CHECK(elapsed > 0.4 && elapsed < 5.0, "took %f s", elapsed);

    CHECK(runCli("-f instances/br17.atsp -a all --csv", out, sizeof(out)) == 0 && strstr(out, "br17,17,held-karp,0,1,39.000000,0.000,") && strstr(out, "br17,17,ils,0,1,39.000000,0.000,"), "%s", out);
    CHECK(runCli("-f instances/br17.atsp -a 2opt", out, sizeof(out)) == 1, "2-Opt on an ATSP");
    CHECK(runCli("-f instances/C101.txt -o 828.94 --time 1", out, sizeof(out)) == 0 && strstr(out, "Best solution: 828.94 with 10 routes"), "%s", out);

    CHECK(runCli("-f instances/E-n22-k4.vrp -o 375", out, sizeof(out)) == 0 && strstr(out, "Best solution: 375.00 with 4 routes"), "%s", out);
    CHECK(runCli("--help", out, sizeof(out)) == 0 && runCli("--list", out, sizeof(out)) == 0, "help");

    static const char* const bad[] = { "", "-n 2", "-n x", "-n 10 -f instances/gr17.tsp", "-n 10 -a nope", "-n 10 -r 0", "-n 10 -s -1", "-n 10 -o 0", "-n 10 -j 0", "-n 10 --time 0", "-n 10 --time x", "-n 10 extra", "-f nope.tsp", "-f README.md" };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        int status = runCli(bad[i], out, sizeof(out));
        CHECK(status == 1 || status == 2, "'%s' exited with %d", bad[i], status);
    }
}

// cppcheck-suppress constParameter
int main(int argc, char* argv[]) {
    static const struct { const char* name; void (*run)(void); } groups[] = {
        {"parser", testParser}, {"exact", testExact}, {"heuristics", testHeuristics}, {"robustness", testRobustness},
        {"ils", testILS}, {"cvrp", testCVRP}, {"vrptw", testVRPTW}, {"atsp", testATSP}, {"cli", testCli}
    };
    for (size_t i = 0; argc == 2 && i < sizeof(groups) / sizeof(groups[0]); i++) {
        if (strcmp(groups[i].name, argv[1]) != 0) continue;
        if (!freopen("/dev/null", "w", stdout)) return 2;
        groups[i].run();
        fprintf(stderr, "%-11s %5d checks, %d failed\n", argv[1], checks, failures);
        return failures ? 1 : 0;
    }
    fprintf(stderr, "usage: %s parser|exact|heuristics|robustness|ils|cvrp|vrptw|atsp|cli\n", argv[0]);
    return 2;
}