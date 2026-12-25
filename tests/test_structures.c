// test_structures.c - the data structures on their own.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "tests.h"
#include "../headers/DistanceMatrix.h"
#include "../headers/HashMap.h"
#include "../headers/NeighbourList.h"
#include "../headers/PrimMST.h"
#include "../headers/PriorityQueue.h"
#include "../headers/SortedList.h"

static void testHashMap(void) {
    enum { N = 500 }; // enough to grow several times
    HashMap* map = HashMapCreate();
    char key[32];
    unsigned int initialCapacity = map->capacity;
    CHECK(HashMapSize(map) == 0 && HashMapGet(map, "nothing") == -1 && !HashMapRemove(map, "nothing"), "empty map");
    for (int i = 0; i < N; i++) {
        snprintf(key, sizeof(key), "city %d", i);
        CHECK(HashMapPut(map, key, i), "%s", key);
    }
    CHECK(HashMapSize(map) == N && map->capacity > initialCapacity, "size %d, capacity %u", HashMapSize(map), map->capacity);
    for (int i = 0; i < N; i++) {
        snprintf(key, sizeof(key), "city %d", i);
        CHECK(HashMapGet(map, key) == i, "%s: %d", key, HashMapGet(map, key));
    }

    CHECK(HashMapPut(map, "city 7", 1000) && HashMapGet(map, "city 7") == 1000 && HashMapSize(map) == N, "replacing a value");
    for (int i = 0; i < N; i += 2) {
        snprintf(key, sizeof(key), "city %d", i);
        CHECK(HashMapRemove(map, key), "%s", key);
        CHECK(!HashMapRemove(map, key), "%s removed twice", key);
    }
    CHECK(HashMapSize(map) == N / 2 && HashMapGet(map, "city 8") == -1 && HashMapGet(map, "city 9") == 9, "after removing half");

    // the same bin (both hash to the same value), so that a chain is searched and unlinked
    CHECK(HashMapPut(map, "Aa", 1) && HashMapPut(map, "B@", 2) && HashMapGet(map, "Aa") == 1 && HashMapGet(map, "B@") == 2, "collision");
    CHECK(HashMapRemove(map, "Aa") && HashMapGet(map, "B@") == 2, "removing one of a chain");

    CHECK(!HashMapPut(map, NULL, 1) && !HashMapPut(NULL, "a", 1) && HashMapGet(NULL, "a") == -1 && HashMapSize(NULL) == 0, "NULL");
    HashMapDestroy(&map);
    CHECK(map == NULL, "destroyed");
}

static void testPriorityQueue(void) {
    enum { N = 200 };
    for (unsigned int seed = 1; seed <= 20; seed++) {
        srand(seed);
        PriorityQueue* pq = PQCreate(N);
        double key[N];
        int isIn[N];
        for (unsigned int i = 0; i < N; i++) {
            key[i] = rand() % 50; // many ties
            isIn[i] = rand() % 4 != 0;
            if (isIn[i]) PQInsert(pq, i, key[i]);
        }
        for (unsigned int i = 0; i < N; i += 3) {
            if (!isIn[i]) continue;
            double newKey = rand() % 50;
            PQDecreaseKey(pq, i, newKey); // ignored if it is not lower
            key[i] = fmin(key[i], newKey);
        }
        while (!PQIsEmpty(pq)) {
            unsigned int expected = N; // the lowest key, and of those the lowest item
            unsigned int wrong = 0;
            for (unsigned int i = 0; i < N; i++) {
                wrong += PQContains(pq, i) != isIn[i];
                if (isIn[i] && (expected == N || key[i] < key[expected])) expected = i;
            }
            CHECK(wrong == 0, "seed=%u: wrong about %u items", seed, wrong);
            unsigned int item = PQExtractMin(pq);
            CHECK(item == expected, "seed=%u: %u, expected %u", seed, item, expected);
            if (item >= N) break;
            isIn[item] = 0;
        }
        for (unsigned int i = 0; i < N; i++) CHECK(!isIn[i], "seed=%u: %u never came out", seed, i);
        CHECK(PQExtractMin(pq) == N, "empty queue");
        PQInsert(pq, 5, 1.0);
        CHECK(PQExtractMin(pq) == 5, "used again");
        PQDestroy(&pq);
        CHECK(pq == NULL, "destroyed");
    }
}

// against the graph itself, on every kind of graph
static void testDistancesAndNeighbours(void) {
    for (int kind = 0; kind < NUM_KINDS; kind++)
        for (unsigned int n = 2; n <= 30; n += 7) {
            Graph* g = randomGraph(n, (Kind)kind, n);
            double* D = DistanceMatrixBuild(g);
            NeighbourList* nl = NeighbourListBuild(g, 8);
            CHECK(D && nl && nl->k == (n - 1 < 8 ? n - 1 : 8), "%s n=%u", KIND_NAMES[kind], n);
            for (unsigned int v = 0; v < n; v++) {
                unsigned int degree = 0;
                for (unsigned int u = 0; u < n; u++) {
                    CHECK(DIST_AT(D, n, v, u) == GetEdgeWeight(g, v, u), "%s (%u,%u)", KIND_NAMES[kind], v, u);
                    degree += u != v && DIST_AT(D, n, v, u) != DBL_MAX;
                }
                unsigned int count = NeighbourListCount(nl, v);
                CHECK(count == (degree < nl->k ? degree : nl->k), "%s: %u has %u neighbours", KIND_NAMES[kind], v, count);
                double last = 0.0; // the farthest in the list
                unsigned char isListed[30] = {0};
                for (unsigned int i = 0; i < count; i++) {
                    unsigned int u = NeighbourListGet(nl, v, i);
                    CHECK(u < n && u != v && !isListed[u] && DIST_AT(D, n, v, u) >= last, "%s: neighbour %u of %u", KIND_NAMES[kind], i, v);
                    if (u >= n) break;
                    isListed[u] = 1;
                    last = DIST_AT(D, n, v, u);
                }
                for (unsigned int u = 0; u < n; u++)
                    CHECK(u == v || isListed[u] || DIST_AT(D, n, v, u) >= last, "%s: %u is nearer to %u than its list", KIND_NAMES[kind], u, v);
            }
            CHECK(NeighbourListCount(nl, n) == 0, "vertex out of range");
            free(D); NeighbourListDestroy(&nl); GraphDestroy(&g);
        }
}

static void testTour(void) {
    Tour* t = TourCreate(4);
    if (!t) { CHECK(0, "TourCreate"); return; }
    CHECK(t->numVertices == 5 && !TourInvariant(t, 4), "a new tour has no cities yet");
    static const unsigned int path[] = {2, 0, 3, 1, 2};
    memcpy(t->path, path, sizeof(path));
    t->cost = 12.5;
    CHECK(TourInvariant(t, 4) && TourGetCost(t) == 12.5, "valid tour");
    CHECK(!TourInvariant(t, 5) && !TourInvariant(NULL, 4) && TourGetCost(NULL) == -1.0, "wrong size, or none");

    t->path[4] = 0; CHECK(!TourInvariant(t, 4), "not closed");
    t->path[4] = 2; t->path[1] = 3; CHECK(!TourInvariant(t, 4), "repeated city");
    t->path[1] = 4; CHECK(!TourInvariant(t, 4), "city out of range");
    t->path[1] = 0; t->cost = -1.0; CHECK(!TourInvariant(t, 4), "negative cost");
    t->cost = 12.5;

    NamedGraph* ng = NamedGraphCreate(4);
    NamedGraphSetCityName(ng, 2, "Aveiro");
    TourMapCityNames(t, ng);
    CHECK(t->cityNames && !strcmp(t->cityNames[0], "Aveiro") && !strcmp(t->cityNames[1], "0") && !strcmp(t->cityNames[4], "Aveiro"), "names, or numbers without one");

    Tour* copy = TourDeepCopy(t);
    if (!copy) { CHECK(0, "TourDeepCopy"); return; }
    CHECK(copy->path != t->path && copy->cityNames != t->cityNames && TourInvariant(copy, 4) && copy->cost == t->cost, "copy");
    t->path[0] = 1;
    NamedGraphSetCityName(ng, 2, "Porto");
    TourMapCityNames(t, ng); // again: the old names are replaced
    CHECK(copy->path[0] == 2 && !strcmp(copy->cityNames[0], "Aveiro") && !strcmp(t->cityNames[4], "Porto"), "the copy is independent");

    t->path[0] = 4; // one past the last city
    TourMapCityNames(t, ng);
    CHECK(!strcmp(t->cityNames[0], "4"), "invalid city: %s", t->cityNames[0]);
    TourDisplay(t); TourDisplay(NULL);

    CHECK(TourDeepCopy(NULL) == NULL, "copy of nothing");
    TourDestroy(&t); TourDestroy(&copy); NamedGraphDestroy(&ng);
    CHECK(t == NULL && copy == NULL, "destroyed");
}

static void testNamedGraph(void) {
    NamedGraph* ng = NamedGraphCreate(3);
    CHECK(ng && NamedGraphGetCityName(ng, 0) == NULL && NamedGraphGetCityName(ng, 3) == NULL, "no names at first");
    CHECK(NamedGraphGetOrAssignIndex(ng, "A") == 0 && NamedGraphGetOrAssignIndex(ng, "B") == 1 && NamedGraphGetOrAssignIndex(ng, "A") == 0, "names get numbers in order");
    CHECK(NamedGraphSetCityName(ng, 0, "C") && !strcmp(NamedGraphGetCityName(ng, 0), "C"), "renamed");
    CHECK(NamedGraphGetOrAssignIndex(ng, "C") == 0 && NamedGraphGetOrAssignIndex(ng, "A") == 2, "the old name is free again");
    CHECK(NamedGraphGetOrAssignIndex(ng, "D") == -1, "full");
    CHECK(NamedGraphSetCityName(ng, 1, NULL) && NamedGraphGetCityName(ng, 1) == NULL && NamedGraphGetOrAssignIndex(ng, "D") == 1, "name removed");
    CHECK(!NamedGraphSetCityName(ng, 3, "E") && !NamedGraphSetCityName(NULL, 0, "E"), "out of range");
    NamedGraphDestroy(&ng);

    // names given by hand are not taken by the ones given automatically
    ng = NamedGraphCreate(3);
    NamedGraphSetCityName(ng, 0, "X");
    CHECK(NamedGraphGetOrAssignIndex(ng, "Y") == 1 && !strcmp(NamedGraphGetCityName(ng, 0), "X"), "overwrote a name");
    // two cities with the same name: renaming one must not lose the other
    NamedGraphSetCityName(ng, 2, "X");
    NamedGraphSetCityName(ng, 0, "Z");
    CHECK(NamedGraphGetOrAssignIndex(ng, "X") == 2, "lost a repeated name");
    NamedGraphDestroy(&ng);
    CHECK(ng == NULL, "destroyed");
}

static int compareInts(const void* a, const void* b) { return *(const int*)a - *(const int*)b; }

static void testSortedList(void) {
    static int values[] = {5, 1, 4, 2, 3};
    int repeated = 4, missing = 9;
    List* l = ListCreate(compareInts);
    CHECK(ListIsEmpty(l), "new list");
    for (int i = 0; i < 5; i++) CHECK(ListInsert(l, &values[i]) == 0, "%d", values[i]);
    CHECK(ListInsert(l, &repeated) == -1 && ListGetSize(l) == 5, "repeated item");
    ListTestInvariants(l);
    ListMoveToHead(l);
    for (int expected = 1; ListCurrentIsInside(l); ListMoveToNext(l), expected++) CHECK(*(int*)ListGetCurrentItem(l) == expected, "%d", expected);

    CHECK(ListSearch(l, &repeated) == 0 && ListGetCurrentPos(l) == 3 && ListSearch(l, &missing) == -1 && ListGetCurrentPos(l) == 3, "search");
    CHECK(*(int*)ListRemoveCurrent(l) == 4 && *(int*)ListRemoveHead(l) == 1 && *(int*)ListRemoveTail(l) == 5 && ListGetSize(l) == 2, "removals");
    ListTestInvariants(l);
    ListMoveToTail(l);
    CHECK(*(int*)ListGetCurrentItem(l) == 3, "tail");
    ListMoveToPrevious(l);
    CHECK(*(int*)ListGetCurrentItem(l) == 2, "previous");
    while (!ListIsEmpty(l)) ListRemoveHead(l);
    ListDestroy(&l);
}

// (GraphCopy and GraphRemoveEdge are left out: nothing uses them, and they do not work on undirected graphs.)
static void testGraph(void) {
    for (int isDigraph = 0; isDigraph <= 1; isDigraph++) {
        Graph* g = GraphCreate(4, isDigraph, 1);
        CHECK(GraphIsDigraph(g) == isDigraph && GraphIsWeighted(g) && GraphGetNumVertices(g) == 4 && GraphGetNumEdges(g) == 0, "new graph");
        GraphAddWeightedEdge(g, 0, 2, 7.5);
        GraphAddWeightedEdge(g, 0, 1, 3.0);
        GraphAddWeightedEdge(g, 3, 0, 1.0);
        CHECK(GraphGetNumEdges(g) == 3 && GraphCheckInvariants(g), "edges");
        CHECK(GetEdgeWeight(g, 0, 2) == 7.5 && GetEdgeWeight(g, 2, 0) == (isDigraph ? DBL_MAX : 7.5) && GetEdgeWeight(g, 1, 3) == DBL_MAX && GetEdgeWeight(g, 1, 1) == 0.0, "weights");
        unsigned int* adjacent = GraphGetAdjacentsTo(g, 0);
        double* distances = GraphGetDistancesToAdjacents(g, 0);
        CHECK(adjacent[0] == (isDigraph ? 2u : 3u) && adjacent[1] == 1 && adjacent[2] == 2 && distances[1] == 3.0 && distances[2] == 7.5, "adjacents, in order");
        free(adjacent); free(distances);
        if (isDigraph) CHECK(GraphGetVertexOutDegree(g, 0) == 2 && GraphGetVertexInDegree(g, 0) == 1 && GraphGetMaxOutDegree(g) == 2, "degrees");
        else CHECK(GraphGetVertexDegree(g, 0) == 3 && GraphGetMaxDegree(g) == 3 && GraphGetAverageDegree(g) == 1.5, "degrees");
        GraphDestroy(&g);
        CHECK(g == NULL, "destroyed");

        g = GraphCreateComplete(5, isDigraph);
        CHECK(GraphIsComplete(g) && GraphGetNumEdges(g) == (isDigraph ? 20u : 10u) && GraphCheckInvariants(g), "complete graph");
        GraphDestroy(&g);
    }

    FILE* f = tmpfile();
    if (!f) { CHECK(0, "tmpfile"); return; }
    fputs("3 0 1\n0 1 2.5\n1 2 4\n", f);
    rewind(f);
    Graph* g = GraphFromFile(f);
    CHECK(g && GraphGetNumVertices(g) == 3 && GraphGetNumEdges(g) == 2 && GetEdgeWeight(g, 1, 0) == 2.5, "from a file");
    GraphDestroy(&g);
    fclose(f);
}

// against the cheapest way to connect everything found by adding edges from the shortest (Kruskal)
static void testSpanningTree(void) {
    for (int kind = 0; kind < NUM_KINDS; kind++)
        for (unsigned int seed = 1; seed <= 5; seed++) {
            unsigned int n = 10 + seed, group[16], groups = n;
            Graph* g = randomGraph(n, (Kind)kind, seed);
            double cost = 0.0;
            for (unsigned int v = 0; v < n; v++) group[v] = v;
            while (groups > 1) {
                unsigned int a = 0, b = 0;
                double best = DBL_MAX;
                for (unsigned int i = 0; i < n; i++)
                    for (unsigned int j = i + 1; j < n; j++)
                        if (group[i] != group[j] && GetEdgeWeight(g, i, j) < best) { best = GetEdgeWeight(g, i, j); a = i; b = j; }
                if (best == DBL_MAX) break; // not connected
                cost += best;
                groups--;
                unsigned int old = group[b];
                for (unsigned int v = 0; v < n; v++) if (group[v] == old) group[v] = group[a];
            }
            Graph* tree = MST_PrimGraph(g);
            CHECK(groups == 1 && tree && GraphGetNumEdges(tree) == n - 1, "%s seed=%u", KIND_NAMES[kind], seed);
            CHECK(near(Prim_CalculateMSTCost(g), cost), "%s seed=%u: %f, expected %f", KIND_NAMES[kind], seed, Prim_CalculateMSTCost(g), cost);
            GraphDestroy(&tree); GraphDestroy(&g);
        }
}

void testStructures(void) {
    testSortedList();
    testGraph();
    testHashMap();
    testNamedGraph();
    testPriorityQueue();
    testDistancesAndNeighbours();
    testTour();
    testSpanningTree();
}
