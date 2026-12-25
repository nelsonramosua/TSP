// test_graphs.c - the predefined graphs of GraphFactory.c.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "tests.h"
#include "../headers/GraphFactory.h"

void testGraphs(void) {
    // optimum: published for the TSPLIB graphs, and found by Held-Karp for the others, so that an edge changed by mistake is noticed
    static const struct { const char* name; NamedGraph* (*create)(void); unsigned int numVertices; double optimum; int hasNames; } graphs[] = {
        {"Aula", CreateGraphAula, 4, 97, 1}, {"Triangle3", CreateTriangleGraph3, 3, 12, 0}, {"Square4", CreateSquareGraph4, 4, 4, 0},
        {"AveiroCities", CreateAveiroCitiesGraph, 7, 202.5, 1}, {"Portugal12", CreatePortugal12CitiesGraph, 12, 1398, 1}, {"Europe12", CreateEurope12CitiesGraph, 12, 9057.46, 1},
        {"Matrix15", CreateMatrixGraph15, 15, 129, 0}, {"Matrix20", CreateMatrixGraph20, 20, 43, 0}, {"Euclidean15", CreateEuclideanGraph15, 15, 49, 0},
        {"NonMetric8", CreateNonMetricGraph8, 8, 30, 0},
        {"Eil51", CreateEil51Graph, 51, 426, 0}, {"Oliver30", CreateOliver30Graph, 30, 420, 0}, {"Swiss42", CreateSwiss42Graph, 42, 1273, 0},
        {"Bays29", CreateBays29Graph, 29, 2020, 0}, {"KroA100", CreateKroA100Graph, 100, 0, 0}, {"A280", CreateA280Graph, 280, 0, 0}, // 0: checked by the ils group
    };
    for (size_t i = 0; i < sizeof(graphs) / sizeof(graphs[0]); i++) {
        const char* name = graphs[i].name;
        NamedGraph* ng = graphs[i].create();
        CHECK(ng && ng->g, "%s", name);
        if (!ng) continue;
        unsigned int n = GraphGetNumVertices(ng->g);
        CHECK(n == graphs[i].numVertices && GraphGetNumEdges(ng->g) == n * (n - 1) / 2 && GraphCheckInvariants(ng->g), "%s: %u vertices, %u edges", name, n, GraphGetNumEdges(ng->g));
        if (graphs[i].hasNames) for (unsigned int v = 0; v < n; v++) CHECK(NamedGraphGetCityName(ng, v) != NULL, "%s: vertex %u has no name", name, v);
        if (graphs[i].optimum != 0) {
            double cost = solve("bnc", ng->g, name);
            CHECK(near(cost, graphs[i].optimum), "%s: %f, expected %f", name, cost, graphs[i].optimum);
        }
        NamedGraphDestroy(&ng);
    }

    srand(3);
    NamedGraph* a = CreateRandomEuclideanGraph(40, 1000, 500);
    srand(3);
    NamedGraph* b = CreateRandomEuclideanGraph(40, 1000, 500);
    CHECK(a && b && GraphGetNumEdges(a->g) == 780, "random graph");
    for (unsigned int i = 0; i < 40; i++)
        for (unsigned int j = i + 1; j < 40; j++) {
            double w = GetEdgeWeight(a->g, i, j);
            CHECK(w == GetEdgeWeight(b->g, i, j) && w == round(w) && w <= 1119, "random graph (%u,%u): %f", i, j, w); // the diagonal: 1118.03
        }
    NamedGraphDestroy(&a); NamedGraphDestroy(&b);
}
