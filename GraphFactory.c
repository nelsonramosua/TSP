// GraphFactory.c - Creates some test graphs.
//
// Nelson Ramos, 124921.
//
// November, 2025.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "headers/GraphFactory.h"
#include "TravelingSalesmanProblem.h"
#include <stdlib.h>
#include <math.h>

/*
I suggest you add your own test graphs! To that effect, here's how you do it in this code base:
1) Firstly, you define a function in the header, GraphFactory.h. pex: NamedGraph* CreateGraphTest(void);
2) Then, you have to implement that function here. To that effect, you have two options:
    i) If you want the graph to have named vertices (pex, Cities (see CreateGraphAula() )),
        you use GraphFactory_AddEdgeByCityNames(NamedGraph* namedGraph, const char* nameA, const char* nameB, double weight);
        pex: GraphFactory_AddEdgeByCityNames(namedGraph, "A", "B", 20); this defines an edge between vertice A and vertice B w/ weight 20.
        TourDisplay will then print the path with the named vertices (pex: A -> B -> C -> D -> A).
    ii) Otherwise, if you just want a simpler Graph with indices as verticeNames (see, pex, CreateMatrixGraph15() )
        you simply use GraphAddWeightedEdge(namedGraph->g, vert1, vert2, weight);
        pex: GraphAddWeightedEdge(namedGraph->g, 0, 1, 20); this defines an edge between vertice of index 0 and vertice of index 1 w/ weight 20.
        TourDisplay will then print the path with vertices' indices (pex: 0 -> 1 -> 2 -> 3 -> 0). (mapping equivalent to A -> B -> C -> D -> A).
3) Finally, you call this creatorFun in the testDriver, TSPTest.c, in main().
    pex, with the this example, testRunNamedGraph(CreateGraphTest, "NAME (you put nane here)", -1);
    Now, about that last value (-1): if you KNOW (well-known example, pex TSPLIB) the bestCost, you put it there,
    however, if you want Held-Karp DP to try to find the real bestCost, you leave it at -1.
    Just beware that I've defined it so Held-Karp only runs for numVertices <= 20.
    So, for N>20, you will have no realBestCost (no exact algorithm has runtime for determining it).
    In any case, you still have the two lower bound !estimations! (MST (by Prim) and Held-Karp Lagrangian Relaxation (not to be confused with Held-Karp DP!)).
    which will be lower but let you have some idea of the bestTourCost.

Reviewing: Add prototype in GraphFactory.h. Add function here (see by example from given ones). Call it in Test Driver.
*/

// helper to write graph automatically to /graphs/<name>.dot
static void _writeDOT(const NamedGraph* ng, const char* name) {
    char path[256];
    snprintf(path, sizeof(path), "graphs/%s.dot", name); // try to avoid buffer overflow...
    GraphWriteDOT(ng->g, path, ng->cityNames);
}

// helper to calc euclidean distance between two points
static double _euclideanDistance(double x1, double y1, double x2, double y2) {
    double dx = x1 - x2;
    double dy = y1 - y2;
    return round(sqrt(dx*dx + dy*dy)); // if you want weights to have decimal points, don't round. (One of these actually uses unrounded values).
}

static void GraphFactory_AddEdgeByCityNames(NamedGraph* namedGraph, const char* nameA, const char* nameB, double weight) {
    int indexA = NamedGraphGetOrAssignIndex(namedGraph, nameA);
    if (indexA == -1) return;
    int indexB = NamedGraphGetOrAssignIndex(namedGraph, nameB);
    if (indexB == -1) return;

    GraphAddWeightedEdge(namedGraph->g, (unsigned int)indexA, (unsigned int)indexB, weight);
}

NamedGraph* CreateGraphAula(void) {
    unsigned int numVertices = 4;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    GraphFactory_AddEdgeByCityNames(namedGraph, "A", "B", 20);
    GraphFactory_AddEdgeByCityNames(namedGraph, "A", "C", 42);
    GraphFactory_AddEdgeByCityNames(namedGraph, "A", "D", 35);
    GraphFactory_AddEdgeByCityNames(namedGraph, "B", "D", 34);
    GraphFactory_AddEdgeByCityNames(namedGraph, "B", "C", 30);
    GraphFactory_AddEdgeByCityNames(namedGraph, "C", "D", 12);

    _writeDOT(namedGraph, "GraphAula");

    return namedGraph;
}

// Aveiro District municipalities
NamedGraph* CreateAveiroCitiesGraph(void) {
    unsigned int numVertices = 7;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    // Municipalities: Oliveira do Bairro, Anadia, Águeda, Ílhavo, Vagos, Arouca, Sever do Vouga
    GraphFactory_AddEdgeByCityNames(namedGraph, "Oliveira do Bairro", "Anadia", 12);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Oliveira do Bairro", "Águeda", 12);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Oliveira do Bairro", "Ílhavo", 21);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Oliveira do Bairro", "Vagos", 19);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Oliveira do Bairro", "Arouca", 78);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Oliveira do Bairro", "Sever do Vouga", 40);


    GraphFactory_AddEdgeByCityNames(namedGraph, "Anadia", "Águeda", 19);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Anadia", "Ílhavo", 32);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Anadia", "Vagos", 32);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Anadia", "Arouca", 90);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Anadia", "Sever do Vouga", 46);

    GraphFactory_AddEdgeByCityNames(namedGraph, "Águeda", "Ílhavo", 25);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Águeda", "Vagos", 25);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Águeda", "Arouca", 71);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Águeda", "Sever do Vouga", 31);


    GraphFactory_AddEdgeByCityNames(namedGraph, "Ílhavo", "Vagos", 6.5);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Ílhavo", "Arouca", 77);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Ílhavo", "Sever do Vouga", 45);

    GraphFactory_AddEdgeByCityNames(namedGraph, "Vagos", "Arouca", 82);
    GraphFactory_AddEdgeByCityNames(namedGraph, "Vagos", "Sever do Vouga", 50);

    GraphFactory_AddEdgeByCityNames(namedGraph, "Arouca", "Sever do Vouga", 38);

    _writeDOT(namedGraph, "AveiroCitiesGraph");

    return namedGraph;
}

NamedGraph* CreatePortugal12CitiesGraph(void) {
    unsigned int numVertices = 12;
    NamedGraph* ng = NamedGraphCreate(numVertices);
    if (!ng) return NULL;

    GraphFactory_AddEdgeByCityNames(ng, "Lisboa", "Porto", 313);
    GraphFactory_AddEdgeByCityNames(ng, "Lisboa", "Coimbra", 196);
    GraphFactory_AddEdgeByCityNames(ng, "Lisboa", "Braga", 366);
    GraphFactory_AddEdgeByCityNames(ng, "Lisboa", "Aveiro", 244);
    GraphFactory_AddEdgeByCityNames(ng, "Lisboa", "Faro", 299);
    GraphFactory_AddEdgeByCityNames(ng, "Lisboa", "Leiria", 129);
    GraphFactory_AddEdgeByCityNames(ng, "Lisboa", "Santarém", 78);
    GraphFactory_AddEdgeByCityNames(ng, "Lisboa", "Setúbal", 48);
    GraphFactory_AddEdgeByCityNames(ng, "Lisboa", "Viseu", 292);
    GraphFactory_AddEdgeByCityNames(ng, "Lisboa", "Évora", 150);
    GraphFactory_AddEdgeByCityNames(ng, "Lisboa", "Guimarães", 395);

    GraphFactory_AddEdgeByCityNames(ng, "Porto", "Coimbra", 117);
    GraphFactory_AddEdgeByCityNames(ng, "Porto", "Braga", 53);
    GraphFactory_AddEdgeByCityNames(ng, "Porto", "Aveiro", 68);
    GraphFactory_AddEdgeByCityNames(ng, "Porto", "Faro", 570);
    GraphFactory_AddEdgeByCityNames(ng, "Porto", "Leiria", 184);
    GraphFactory_AddEdgeByCityNames(ng, "Porto", "Santarém", 254);
    GraphFactory_AddEdgeByCityNames(ng, "Porto", "Setúbal", 308);
    GraphFactory_AddEdgeByCityNames(ng, "Porto", "Viseu", 133);
    GraphFactory_AddEdgeByCityNames(ng, "Porto", "Évora", 620);
    GraphFactory_AddEdgeByCityNames(ng, "Porto", "Guimarães", 55);

    GraphFactory_AddEdgeByCityNames(ng, "Coimbra", "Braga", 100);
    GraphFactory_AddEdgeByCityNames(ng, "Coimbra", "Aveiro", 60);
    GraphFactory_AddEdgeByCityNames(ng, "Coimbra", "Faro", 500);
    GraphFactory_AddEdgeByCityNames(ng, "Coimbra", "Leiria", 130);
    GraphFactory_AddEdgeByCityNames(ng, "Coimbra", "Santarém", 165);
    GraphFactory_AddEdgeByCityNames(ng, "Coimbra", "Setúbal", 200);
    GraphFactory_AddEdgeByCityNames(ng, "Coimbra", "Viseu", 75);
    GraphFactory_AddEdgeByCityNames(ng, "Coimbra", "Évora", 360);
    GraphFactory_AddEdgeByCityNames(ng, "Coimbra", "Guimarães", 140);

    GraphFactory_AddEdgeByCityNames(ng, "Braga", "Aveiro", 135);
    GraphFactory_AddEdgeByCityNames(ng, "Braga", "Faro", 580);
    GraphFactory_AddEdgeByCityNames(ng, "Braga", "Leiria", 210);
    GraphFactory_AddEdgeByCityNames(ng, "Braga", "Santarém", 320);
    GraphFactory_AddEdgeByCityNames(ng, "Braga", "Setúbal", 350);
    GraphFactory_AddEdgeByCityNames(ng, "Braga", "Viseu", 150);
    GraphFactory_AddEdgeByCityNames(ng, "Braga", "Évora", 600);
    GraphFactory_AddEdgeByCityNames(ng, "Braga", "Guimarães", 22);

    GraphFactory_AddEdgeByCityNames(ng, "Aveiro", "Faro", 500);
    GraphFactory_AddEdgeByCityNames(ng, "Aveiro", "Leiria", 100);
    GraphFactory_AddEdgeByCityNames(ng, "Aveiro", "Santarém", 180);
    GraphFactory_AddEdgeByCityNames(ng, "Aveiro", "Setúbal", 200);
    GraphFactory_AddEdgeByCityNames(ng, "Aveiro", "Viseu", 100);
    GraphFactory_AddEdgeByCityNames(ng, "Aveiro", "Évora", 400);
    GraphFactory_AddEdgeByCityNames(ng, "Aveiro", "Guimarães", 110);

    GraphFactory_AddEdgeByCityNames(ng, "Faro", "Leiria", 450);
    GraphFactory_AddEdgeByCityNames(ng, "Faro", "Santarém", 380);
    GraphFactory_AddEdgeByCityNames(ng, "Faro", "Setúbal", 250);
    GraphFactory_AddEdgeByCityNames(ng, "Faro", "Viseu", 500);
    GraphFactory_AddEdgeByCityNames(ng, "Faro", "Évora", 250);
    GraphFactory_AddEdgeByCityNames(ng, "Faro", "Guimarães", 580);

    GraphFactory_AddEdgeByCityNames(ng, "Leiria", "Santarém", 70);
    GraphFactory_AddEdgeByCityNames(ng, "Leiria", "Setúbal", 100);
    GraphFactory_AddEdgeByCityNames(ng, "Leiria", "Viseu", 180);
    GraphFactory_AddEdgeByCityNames(ng, "Leiria", "Évora", 260);
    GraphFactory_AddEdgeByCityNames(ng, "Leiria", "Guimarães", 210);

    GraphFactory_AddEdgeByCityNames(ng, "Santarém", "Setúbal", 45);
    GraphFactory_AddEdgeByCityNames(ng, "Santarém", "Viseu", 230);
    GraphFactory_AddEdgeByCityNames(ng, "Santarém", "Évora", 150);
    GraphFactory_AddEdgeByCityNames(ng, "Santarém", "Guimarães", 300);

    GraphFactory_AddEdgeByCityNames(ng, "Setúbal", "Viseu", 310);
    GraphFactory_AddEdgeByCityNames(ng, "Setúbal", "Évora", 90);
    GraphFactory_AddEdgeByCityNames(ng, "Setúbal", "Guimarães", 360);

    GraphFactory_AddEdgeByCityNames(ng, "Viseu", "Évora", 400);
    GraphFactory_AddEdgeByCityNames(ng, "Viseu", "Guimarães", 130);

    GraphFactory_AddEdgeByCityNames(ng, "Évora", "Guimarães", 600);

    _writeDOT(ng, "Portugal12CitiesGraph");
    return ng;
}

// https://www.researchgate.net/publication/362233733_Determining_Best_Travelling_Salesman_Route_of_12_Cities_of_Europe
// We corroborate those results.
NamedGraph* CreateEurope12CitiesGraph(void) {
    unsigned int numVertices = 12;
    NamedGraph* ng = NamedGraphCreate(numVertices);
    if (!ng) return NULL;

    GraphFactory_AddEdgeByCityNames(ng, "Barcelona", "Venice", 935.17);
    GraphFactory_AddEdgeByCityNames(ng, "Barcelona", "Copenhagen", 1760.56);
    GraphFactory_AddEdgeByCityNames(ng, "Barcelona", "Paris", 831.37);
    GraphFactory_AddEdgeByCityNames(ng, "Barcelona", "Vilnius", 2248.37);
    GraphFactory_AddEdgeByCityNames(ng, "Barcelona", "Amsterdam", 1239.1);
    GraphFactory_AddEdgeByCityNames(ng, "Barcelona", "London", 1139.4);
    GraphFactory_AddEdgeByCityNames(ng, "Barcelona", "Istanbul", 2232.73);
    GraphFactory_AddEdgeByCityNames(ng, "Barcelona", "Lisbon", 1007.1);
    GraphFactory_AddEdgeByCityNames(ng, "Barcelona", "Budapest", 1497.22);
    GraphFactory_AddEdgeByCityNames(ng, "Barcelona", "Warsaw", 1863.34);
    GraphFactory_AddEdgeByCityNames(ng, "Barcelona", "Kyiv", 2394.18);

    GraphFactory_AddEdgeByCityNames(ng, "Venice", "Copenhagen", 1139.82);
    GraphFactory_AddEdgeByCityNames(ng, "Venice", "Paris", 846.63);
    GraphFactory_AddEdgeByCityNames(ng, "Venice", "Vilnius", 1378.49);
    GraphFactory_AddEdgeByCityNames(ng, "Venice", "Amsterdam", 942.61);
    GraphFactory_AddEdgeByCityNames(ng, "Venice", "London", 1137.52);
    GraphFactory_AddEdgeByCityNames(ng, "Venice", "Istanbul", 1431.39);
    GraphFactory_AddEdgeByCityNames(ng, "Venice", "Lisbon", 1916.16);
    GraphFactory_AddEdgeByCityNames(ng, "Venice", "Budapest", 562.13);
    GraphFactory_AddEdgeByCityNames(ng, "Venice", "Warsaw", 985.38);
    GraphFactory_AddEdgeByCityNames(ng, "Venice", "Kyiv", 1460.25);

    GraphFactory_AddEdgeByCityNames(ng, "Copenhagen", "Paris", 1028.85);
    GraphFactory_AddEdgeByCityNames(ng, "Copenhagen", "Vilnius", 813.47);
    GraphFactory_AddEdgeByCityNames(ng, "Copenhagen", "Amsterdam", 621.64);
    GraphFactory_AddEdgeByCityNames(ng, "Copenhagen", "London", 956.13);
    GraphFactory_AddEdgeByCityNames(ng, "Copenhagen", "Istanbul", 2021.7);
    GraphFactory_AddEdgeByCityNames(ng, "Copenhagen", "Lisbon", 2479.49);
    GraphFactory_AddEdgeByCityNames(ng, "Copenhagen", "Budapest", 1013.3);
    GraphFactory_AddEdgeByCityNames(ng, "Copenhagen", "Warsaw", 671.75);
    GraphFactory_AddEdgeByCityNames(ng, "Copenhagen", "Kyiv", 1328.22);

    GraphFactory_AddEdgeByCityNames(ng, "Paris", "Vilnius", 1697.96);
    GraphFactory_AddEdgeByCityNames(ng, "Paris", "Amsterdam", 430.79);
    GraphFactory_AddEdgeByCityNames(ng, "Paris", "London", 342.15);
    GraphFactory_AddEdgeByCityNames(ng, "Paris", "Istanbul", 2256.92);
    GraphFactory_AddEdgeByCityNames(ng, "Paris", "Lisbon", 1452.69);
    GraphFactory_AddEdgeByCityNames(ng, "Paris", "Budapest", 1246.38);
    GraphFactory_AddEdgeByCityNames(ng, "Paris", "Warsaw", 1368.29);
    GraphFactory_AddEdgeByCityNames(ng, "Paris", "Kyiv", 2025.73);

    GraphFactory_AddEdgeByCityNames(ng, "Vilnius", "Amsterdam", 1366.86);
    GraphFactory_AddEdgeByCityNames(ng, "Vilnius", "London", 1722.96);
    GraphFactory_AddEdgeByCityNames(ng, "Vilnius", "Istanbul", 1544.93);
    GraphFactory_AddEdgeByCityNames(ng, "Vilnius", "Lisbon", 3121.04);
    GraphFactory_AddEdgeByCityNames(ng, "Vilnius", "Budapest", 909.71);
    GraphFactory_AddEdgeByCityNames(ng, "Vilnius", "Warsaw", 393.15);
    GraphFactory_AddEdgeByCityNames(ng, "Vilnius", "Kyiv", 589.1);

    GraphFactory_AddEdgeByCityNames(ng, "Amsterdam", "London", 357.32);
    GraphFactory_AddEdgeByCityNames(ng, "Amsterdam", "Istanbul", 2211.92);
    GraphFactory_AddEdgeByCityNames(ng, "Amsterdam", "Lisbon", 1864.51);
    GraphFactory_AddEdgeByCityNames(ng, "Amsterdam", "Budapest", 1145.72);
    GraphFactory_AddEdgeByCityNames(ng, "Amsterdam", "Warsaw", 1093.46);
    GraphFactory_AddEdgeByCityNames(ng, "Amsterdam", "Kyiv", 1780.9);

    GraphFactory_AddEdgeByCityNames(ng, "London", "Istanbul", 2499.8);
    GraphFactory_AddEdgeByCityNames(ng, "London", "Lisbon", 1586.38);
    GraphFactory_AddEdgeByCityNames(ng, "London", "Budapest", 1449.23);
    GraphFactory_AddEdgeByCityNames(ng, "London", "Warsaw", 1448.11);
    GraphFactory_AddEdgeByCityNames(ng, "London", "Kyiv", 2133.4);

    GraphFactory_AddEdgeByCityNames(ng, "Istanbul", "Lisbon", 3236.47);
    GraphFactory_AddEdgeByCityNames(ng, "Istanbul", "Budapest", 1068.65);
    GraphFactory_AddEdgeByCityNames(ng, "Istanbul", "Warsaw", 1386.04);
    GraphFactory_AddEdgeByCityNames(ng, "Istanbul", "Kyiv", 1056.61);

    GraphFactory_AddEdgeByCityNames(ng, "Lisbon", "Budapest", 2470.12);
    GraphFactory_AddEdgeByCityNames(ng, "Lisbon", "Warsaw", 2759.71);
    GraphFactory_AddEdgeByCityNames(ng, "Lisbon", "Kyiv", 3352.59);

    GraphFactory_AddEdgeByCityNames(ng, "Budapest", "Warsaw", 544.88);
    GraphFactory_AddEdgeByCityNames(ng, "Budapest", "Kyiv", 898.99);

    GraphFactory_AddEdgeByCityNames(ng, "Warsaw", "Kyiv", 689.56);

    _writeDOT(ng, "Europe12CitiesGraph");
    return ng;
}

NamedGraph* CreateMatrixGraph15(void) {
    unsigned int numVertices = 15;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    const double w[15][15] = {
        {0, 12, 7, 23, 9, 34, 15, 28, 18, 14, 30, 16, 25, 20, 10},
        {12, 0, 8, 17, 11, 22, 13, 19, 21, 25, 29, 14, 18, 16, 12},
        {7, 8, 0, 15, 14, 20, 12, 17, 22, 19, 24, 10, 16, 18, 11},
        {23, 17, 15, 0, 9, 11, 8, 20, 12, 25, 30, 14, 19, 21, 17},
        {9, 11, 14, 9, 0, 7, 16, 18, 22, 15, 20, 12, 13, 10, 8},
        {34, 22, 20, 11, 7, 0, 14, 19, 17, 25, 12, 16, 18, 15, 13},
        {15, 13, 12, 8, 16, 14, 0, 6, 19, 21, 23, 17, 14, 12, 9},
        {28, 19, 17, 20, 18, 19, 6, 0, 11, 15, 14, 12, 13, 16, 10},
        {18, 21, 22, 12, 22, 17, 19, 11, 0, 9, 13, 14, 15, 12, 8},
        {14, 25, 19, 25, 15, 25, 21, 15, 9, 0, 10, 11, 18, 14, 12},
        {30, 29, 24, 30, 20, 12, 23, 14, 13, 10, 0, 7, 16, 19, 15},
        {16, 14, 10, 14, 12, 16, 17, 12, 14, 11, 7, 0, 8, 10, 9},
        {25, 18, 16, 19, 13, 18, 14, 13, 15, 18, 16, 8, 0, 5, 12},
        {20, 16, 18, 21, 10, 15, 12, 16, 12, 14, 19, 10, 5, 0, 11},
        {10, 12, 11, 17, 8, 13, 9, 10, 8, 12, 15, 9, 12, 11, 0}
    };

    for (unsigned int vert1 = 0; vert1 < numVertices; vert1++)
        for (unsigned int vert2 = vert1 + 1; vert2 < numVertices; vert2++)
            GraphAddWeightedEdge(namedGraph->g, vert1, vert2, w[vert1][vert2]);

    _writeDOT(namedGraph, "MatrixGraph15");

    return namedGraph;
}

NamedGraph* CreateMatrixGraph20(void) {
    unsigned int numVertices = 20;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices); // always return NamedGraph
    if (!namedGraph) return NULL;

    const double w[20][20] = {
        {0,2,4,6,7,5,8,10,9,11,12,14,13,15,16,17,18,19,20,21},
        {2,0,2,4,5,3,6,8,7,9,10,12,11,13,14,15,16,17,18,19},
        {4,2,0,2,3,1,4,6,5,7,8,10,9,11,12,13,14,15,16,17},
        {6,4,2,0,1,3,2,4,3,5,6,8,7,9,10,11,12,13,14,15},
        {7,5,3,1,0,2,1,3,2,4,5,7,6,8,9,10,11,12,13,14},
        {5,3,1,3,2,0,2,4,3,5,6,8,7,9,10,11,12,13,14,15},
        {8,6,4,2,1,2,0,2,1,3,4,6,5,7,8,9,10,11,12,13},
        {10,8,6,4,3,4,2,0,1,2,4,5,6,7,8,9,10,11,12,13},
        {9,7,5,3,2,3,1,1,0,1,3,4,5,6,7,8,9,10,11,12},
        {11,9,7,5,4,5,3,2,1,0,2,3,4,5,6,7,8,9,10,11},
        {12,10,8,6,5,6,4,4,3,2,0,2,3,4,5,6,7,8,9,10},
        {14,12,10,8,7,8,6,5,4,3,2,0,1,2,3,4,5,6,7,8},
        {13,11,9,7,6,7,5,6,5,4,3,1,0,1,2,3,4,5,6,7},
        {15,13,11,9,8,9,7,7,6,5,4,2,1,0,1,2,3,4,5,6},
        {16,14,12,10,9,10,8,8,7,6,5,3,2,1,0,1,2,3,4,5},
        {17,15,13,11,10,11,9,9,8,7,6,4,3,2,1,0,1,2,3,4},
        {18,16,14,12,11,12,10,10,9,8,7,5,4,3,2,1,0,1,2,3},
        {19,17,15,13,12,13,11,11,10,9,8,6,5,4,3,2,1,0,1,2},
        {20,18,16,14,13,14,12,12,11,10,9,7,6,5,4,3,2,1,0,1},
        {21,19,17,15,14,15,13,13,12,11,10,8,7,6,5,4,3,2,1,0}
    };

    for (unsigned int i = 0; i < numVertices; i++)
        for (unsigned int j = i + 1; j < numVertices; j++)
            GraphAddWeightedEdge(namedGraph->g, i, j, w[i][j]);

    _writeDOT(namedGraph, "MatrixGraph20");

    return namedGraph;
}

// Smallest non-trivial TSP: a triangle.
// Only one tour exists (0-1-2-0), so every algorithm must agree; exercises the base cases (closing edge, no legal 2-Opt move).
NamedGraph* CreateTriangleGraph3(void) {
    unsigned int numVertices = 3;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    GraphAddWeightedEdge(namedGraph->g, 0, 1, 3);
    GraphAddWeightedEdge(namedGraph->g, 0, 2, 4);
    GraphAddWeightedEdge(namedGraph->g, 1, 2, 5);

    _writeDOT(namedGraph, "TriangleGraph3");

    return namedGraph;
}

// A unit square with its diagonals.
// The optimal tour follows the four sides (cost 4); a "crossed" tour uses two diagonals (cost 6), so this is the smallest graph where a 2-Opt move actually helps.
NamedGraph* CreateSquareGraph4(void) {
    unsigned int numVertices = 4;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    // sides (weight 1) around the square 0-1-2-3, plus the two diagonals (weight 2)
    GraphAddWeightedEdge(namedGraph->g, 0, 1, 1);
    GraphAddWeightedEdge(namedGraph->g, 1, 2, 1);
    GraphAddWeightedEdge(namedGraph->g, 2, 3, 1);
    GraphAddWeightedEdge(namedGraph->g, 3, 0, 1);
    GraphAddWeightedEdge(namedGraph->g, 0, 2, 2); // diagonal
    GraphAddWeightedEdge(namedGraph->g, 1, 3, 2); // diagonal

    _writeDOT(namedGraph, "SquareGraph4");

    return namedGraph;
}

// A deliberately NON-metric graph: several direct edges are far longer than a two-hop detour (e.g. w(1,4)=30 but w(1,3)+w(3,4)=2+5=7), so the triangle inequality is violated.
// Christofides' 1.5x guarantee assumes a metric, so it does NOT hold here (the tour may exceed 1.5x the optimum), and the MST / Held-Karp-Lagrangian bounds are looser than usual -- but Held-Karp DP (N <= 20) still returns the true optimum, so the comparison stays honest.
NamedGraph* CreateNonMetricGraph8(void) {
    unsigned int numVertices = 8;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    const double w[8][8] = {
        { 0, 10,  3, 20,  7, 15,  4, 25},
        {10,  0,  8,  2, 30,  6, 18,  5},
        { 3,  8,  0, 12,  9, 22,  1, 14},
        {20,  2, 12,  0,  5, 17, 11,  3},
        { 7, 30,  9,  5,  0,  2, 16,  8},
        {15,  6, 22, 17,  2,  0,  9, 13},
        { 4, 18,  1, 11, 16,  9,  0,  6},
        {25,  5, 14,  3,  8, 13,  6,  0}
    };

    for (unsigned int i = 0; i < numVertices; i++)
        for (unsigned int j = i + 1; j < numVertices; j++)
            GraphAddWeightedEdge(namedGraph->g, i, j, w[i][j]);

    _writeDOT(namedGraph, "NonMetricGraph8");

    return namedGraph;
}

// ---------------------- EUCLIDEAN GRAPHS ----------------------

NamedGraph* CreateEuclideanGraph15(void) {
    unsigned int numVertices = 15;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    const double coords[15][2] = {
        {0,0}, {2,0}, {1,1}, {10,0}, {12,0}, {11,1},
        {0,10}, {2,10}, {1,11}, {10,10}, {12,10}, {11,11},
        {5,5}, {6,5}, {5.5,6}
    };

    for (unsigned int i = 0; i < numVertices; i++)
        for (unsigned int j = i + 1; j < numVertices; j++) {
            double dist = _euclideanDistance(coords[i][0], coords[i][1], coords[j][0], coords[j][1]);
            GraphAddWeightedEdge(namedGraph->g, i, j, dist);
        }

    _writeDOT(namedGraph, "EuclideanGraph15");

    return namedGraph;
}

// No .dot file for this one: it has no fixed size, and at 1000 cities the file would be 16 MB.
NamedGraph* CreateRandomEuclideanGraph(unsigned int numVertices, double maxX, double maxY) {
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    double* x = malloc(numVertices * sizeof(double));
    double* y = malloc(numVertices * sizeof(double));
    if (!x || !y) { free(x); free(y); NamedGraphDestroy(&namedGraph); return NULL; }

    for (unsigned int i = 0; i < numVertices; i++) {
        x[i] = ((double)rand() / RAND_MAX) * maxX;
        y[i] = ((double)rand() / RAND_MAX) * maxY;
    }

    // downwards, so that each edge lands at the head of the (sorted, linked) adjacency lists instead of walking them to the end
    for (unsigned int i = numVertices; i-- > 0;)
        for (unsigned int j = numVertices; j-- > i + 1;) {
            double weight = _euclideanDistance(x[i], y[i], x[j], y[j]);
            GraphAddWeightedEdge(namedGraph->g, i, j, weight);
        }

    free(x); free(y);

    return namedGraph;
}

// tsplib graph. Best solution: 426
NamedGraph* CreateEil51Graph(void) {
    const unsigned int numVertices = 51;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    const double coords[51][2] = {
        {37, 52}, {49, 49}, {52, 64}, {20, 26}, {40, 30},
        {21, 47}, {17, 63}, {31, 62}, {52, 33}, {51, 21},
        {42, 41}, {31, 32}, { 5, 25}, {12, 42}, {36, 16},
        {52, 41}, {27, 23}, {17, 33}, {13, 13}, {57, 58},
        {62, 42}, {42, 57}, {16, 57}, { 8, 52}, {07, 38},
        {27, 68}, {30, 48}, {43, 67}, {58, 48}, {58, 27},
        {37, 69}, {38, 46}, {46, 10}, {61, 33}, {62, 63},
        {63, 69}, {32, 22}, {45, 35}, {59, 15}, { 5,  6},
        {10, 17}, {21, 10}, { 5, 64}, {30, 15}, {39, 10},
        {32, 39}, {25, 32}, {25, 55}, {48, 28}, {56, 37},
        {30, 40}
    };

    for (unsigned int i = 0; i < numVertices; i++)
        for (unsigned int j = i + 1; j < numVertices; j++) {
            double dist = _euclideanDistance(coords[i][0], coords[i][1], coords[j][0], coords[j][1]);
            GraphAddWeightedEdge(namedGraph->g, i, j, dist);
        }

    _writeDOT(namedGraph, "Eil51Graph");

    return namedGraph;
}

// tsplib graph: oliver30. Best solution: 420
NamedGraph* CreateOliver30Graph(void) {
    const unsigned int numVertices = 30;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    // (Oliver et al. 1987)
    const double coords[30][2] = {
        {54, 67}, {54, 62}, {37, 84}, {41, 94}, {2, 99},
        {7, 64}, {25, 62}, {22, 60}, {18, 54}, {4, 50},
        {13, 40}, {18, 40}, {24, 42}, {25, 38}, {44, 35},
        {41, 26}, {45, 21}, {58, 35}, {62, 32}, {82, 7},
        {91, 38}, {83, 46}, {71, 44}, {64, 60}, {68, 58},
        {83, 69}, {87, 76}, {74, 78}, {71, 71}, {58, 69}
    };

    for (unsigned int i = 0; i < numVertices; i++)
        for (unsigned int j = i + 1; j < numVertices; j++) {
            double dist = _euclideanDistance(coords[i][0], coords[i][1], coords[j][0], coords[j][1]);
            GraphAddWeightedEdge(namedGraph->g, i, j, dist);
        }

    _writeDOT(namedGraph, "Oliver30Graph");

    return namedGraph;
}

// tsplib graph. Best solution: 1273
NamedGraph* CreateSwiss42Graph(void) {
    const unsigned int numVertices = 42;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    const double w[42][42] = {
        {0, 15, 30, 23, 32, 55, 33, 37, 92, 114, 92, 110, 96, 90, 74, 76, 82, 67, 72, 78, 82, 159, 122, 131, 206, 112, 57, 28, 43, 70, 65, 66, 37, 103, 84, 125, 129, 72, 126, 141, 183, 124},
        {15, 0, 34, 23, 27, 40, 19, 32, 93, 117, 88, 100, 87, 75, 63, 67, 71, 69, 62, 63, 96, 164, 132, 131, 212, 106, 44, 33, 51, 77, 75, 72, 52, 118, 99, 132, 132, 67, 139, 148, 186, 122},
        {30, 34, 0, 11, 18, 57, 36, 65, 62, 84, 64, 89, 76, 93, 95, 100, 104, 98, 57, 88, 99, 130, 100, 101, 179, 86, 51, 4, 18, 43, 45, 95, 45, 115, 93, 152, 159, 100, 112, 114, 153, 94},
        {23, 23, 11, 0, 11, 48, 26, 54, 70, 94, 69, 89, 75, 84, 84, 89, 92, 89, 54, 78, 99, 141, 111, 109, 190, 89, 44, 11, 29, 54, 56, 89, 47, 118, 96, 147, 151, 90, 122, 126, 163, 101},
        {32, 27, 18, 11, 0, 40, 20, 58, 67, 92, 61, 78, 65, 76, 83, 89, 91, 95, 43, 72, 110, 141, 116, 105, 190, 81, 34, 19, 35, 57, 63, 97, 58, 129, 107, 156, 158, 92, 129, 127, 161, 95},
        {55, 40, 57, 48, 40, 0, 23, 55, 96, 123, 78, 75, 62, 36, 56, 66, 63, 95, 37, 34, 137, 174, 156, 129, 224, 90, 15, 59, 75, 96, 103, 105, 91, 158, 139, 164, 156, 78, 169, 163, 191, 115},
        {33, 19, 36, 26, 20, 23, 0, 45, 85, 111, 75, 82, 69, 60, 63, 70, 71, 85, 44, 52, 115, 161, 136, 122, 210, 91, 25, 37, 54, 78, 81, 90, 68, 136, 116, 150, 147, 76, 148, 147, 180, 111},
        {37, 32, 65, 54, 58, 55, 45, 0, 124, 149, 118, 126, 113, 80, 42, 42, 49, 40, 87, 60, 94, 195, 158, 163, 242, 135, 65, 63, 79, 106, 101, 50, 66, 118, 104, 109, 103, 36, 160, 178, 218, 153},
        {92, 93, 62, 70, 67, 96, 85, 124, 0, 28, 29, 68, 63, 122, 148, 155, 156, 159, 67, 129, 148, 78, 80, 39, 129, 46, 82, 65, 55, 40, 61, 157, 97, 159, 135, 212, 221, 159, 110, 72, 95, 35},
        {114, 117, 84, 94, 92, 123, 111, 149, 28, 0, 54, 91, 88, 150, 174, 181, 182, 181, 95, 157, 159, 50, 65, 27, 102, 65, 110, 87, 73, 50, 68, 176, 112, 166, 142, 229, 241, 184, 99, 46, 69, 38},
        {92, 88, 64, 69, 61, 78, 75, 118, 29, 54, 0, 39, 34, 99, 134, 142, 141, 157, 44, 110, 161, 103, 109, 52, 154, 22, 63, 68, 66, 61, 81, 158, 107, 175, 151, 216, 219, 150, 137, 100, 115, 37},
        {110, 100, 89, 89, 78, 75, 82, 126, 68, 91, 39, 0, 14, 80, 129, 139, 135, 167, 39, 98, 187, 136, 148, 81, 186, 28, 61, 92, 97, 98, 117, 173, 134, 204, 181, 232, 229, 153, 176, 137, 143, 62},
        {96, 87, 76, 75, 65, 62, 69, 113, 63, 88, 34, 14, 0, 72, 117, 128, 124, 153, 26, 88, 174, 136, 142, 82, 187, 32, 48, 79, 85, 89, 106, 159, 121, 191, 168, 219, 216, 140, 168, 134, 145, 64},
        {90, 75, 93, 84, 76, 36, 60, 80, 122, 150, 99, 80, 72, 0, 59, 71, 63, 116, 56, 25, 170, 201, 189, 151, 252, 104, 44, 95, 111, 130, 138, 130, 127, 192, 174, 186, 172, 90, 205, 193, 214, 135},
        {74, 63, 95, 84, 83, 56, 63, 42, 148, 174, 134, 129, 117, 59, 0, 11, 8, 63, 93, 35, 135, 223, 195, 184, 273, 146, 71, 95, 113, 138, 138, 81, 107, 159, 146, 132, 113, 32, 200, 209, 243, 171},
        {76, 67, 100, 89, 89, 66, 70, 42, 155, 181, 142, 139, 128, 71, 11, 0, 11, 54, 103, 46, 130, 230, 198, 192, 279, 155, 80, 99, 117, 143, 141, 74, 107, 155, 143, 122, 102, 22, 202, 215, 250, 179},
        {82, 71, 104, 92, 91, 63, 71, 49, 156, 182, 141, 135, 124, 63, 8, 11, 0, 65, 100, 39, 140, 232, 203, 192, 281, 153, 78, 103, 121, 147, 146, 85, 115, 164, 152, 133, 112, 33, 208, 218, 251, 178},
        {67, 69, 98, 89, 95, 95, 85, 40, 159, 181, 157, 167, 153, 116, 63, 54, 65, 0, 127, 92, 83, 224, 180, 199, 269, 175, 106, 95, 109, 135, 125, 21, 80, 107, 100, 71, 63, 33, 173, 205, 249, 191},
        {72, 62, 57, 54, 43, 37, 44, 87, 67, 95, 44, 39, 26, 56, 93, 103, 100, 127, 0, 67, 153, 145, 139, 96, 196, 53, 23, 60, 70, 81, 95, 134, 101, 172, 149, 194, 190, 115, 160, 138, 159, 80},
        {78, 63, 88, 78, 72, 34, 52, 60, 129, 157, 110, 98, 88, 25, 35, 46, 39, 92, 67, 0, 152, 207, 188, 162, 258, 119, 48, 89, 107, 129, 134, 108, 114, 176, 159, 163, 147, 66, 200, 197, 224, 147},
        {82, 96, 99, 99, 110, 137, 115, 94, 148, 159, 161, 187, 174, 170, 135, 130, 140, 83, 153, 152, 0, 188, 128, 184, 222, 183, 139, 95, 95, 110, 91, 62, 54, 24, 23, 81, 110, 113, 108, 164, 217, 184},
        {159, 164, 130, 141, 141, 174, 161, 195, 78, 50, 103, 136, 136, 201, 223, 230, 232, 224, 145, 207, 188, 0, 65, 57, 51, 109, 160, 132, 116, 90, 102, 217, 148, 188, 168, 264, 281, 231, 100, 26, 30, 75},
        {122, 132, 100, 111, 116, 156, 136, 158, 80, 65, 109, 148, 142, 189, 195, 198, 203, 180, 139, 188, 128, 65, 0, 91, 94, 126, 145, 100, 82, 60, 57, 167, 99, 126, 106, 208, 230, 194, 36, 39, 94, 103},
        {131, 131, 101, 109, 105, 129, 122, 163, 39, 27, 52, 81, 82, 151, 184, 192, 192, 199, 96, 162, 184, 57, 91, 0, 106, 53, 115, 104, 94, 74, 94, 196, 134, 192, 168, 251, 260, 197, 126, 64, 64, 19},
        {206, 212, 179, 190, 190, 224, 210, 242, 129, 102, 154, 186, 187, 252, 273, 279, 281, 269, 196, 258, 222, 51, 94, 106, 0, 158, 211, 180, 163, 136, 145, 259, 190, 218, 200, 302, 323, 278, 120, 65, 49, 124},
        {112, 106, 86, 89, 81, 90, 91, 135, 46, 65, 22, 28, 32, 104, 146, 155, 153, 175, 53, 119, 183, 109, 126, 53, 158, 0, 75, 89, 88, 83, 103, 178, 129, 197, 173, 236, 238, 166, 156, 111, 115, 34},
        {57, 44, 51, 44, 34, 15, 25, 65, 82, 110, 63, 61, 48, 44, 71, 80, 78, 106, 23, 48, 139, 160, 145, 115, 211, 75, 0, 53, 68, 86, 95, 114, 90, 160, 139, 173, 168, 92, 162, 150, 176, 101},
        {28, 33, 4, 11, 19, 59, 37, 63, 65, 87, 68, 92, 79, 95, 95, 99, 103, 95, 60, 89, 95, 132, 100, 104, 180, 89, 53, 0, 18, 44, 45, 92, 42, 112, 89, 149, 156, 99, 111, 116, 155, 97},
        {43, 51, 18, 29, 35, 75, 54, 79, 55, 73, 66, 97, 85, 111, 113, 117, 121, 109, 70, 107, 95, 116, 82, 94, 163, 88, 68, 18, 0, 27, 27, 103, 42, 109, 85, 157, 168, 115, 94, 98, 140, 90},
        {70, 77, 43, 54, 57, 96, 78, 106, 40, 50, 61, 98, 89, 130, 138, 143, 147, 135, 81, 129, 110, 90, 60, 74, 136, 83, 86, 44, 27, 0, 21, 128, 62, 119, 96, 179, 192, 142, 79, 72, 115, 74},
        {65, 75, 45, 56, 63, 103, 81, 101, 61, 68, 81, 117, 106, 138, 138, 141, 146, 125, 95, 134, 91, 102, 57, 94, 145, 103, 95, 45, 27, 21, 0, 115, 46, 98, 75, 163, 179, 136, 67, 81, 129, 95},
        {66, 72, 95, 89, 97, 105, 90, 50, 157, 176, 158, 173, 159, 130, 81, 74, 85, 21, 134, 108, 62, 217, 167, 196, 259, 178, 114, 92, 103, 128, 115, 0, 69, 86, 81, 60, 65, 54, 158, 195, 243, 190},
        {37, 52, 45, 47, 58, 91, 68, 66, 97, 112, 107, 134, 121, 127, 107, 107, 115, 80, 101, 114, 54, 148, 99, 134, 190, 129, 90, 42, 42, 62, 46, 69, 0, 71, 49, 117, 133, 98, 95, 127, 175, 132},
        {103, 118, 115, 118, 129, 158, 136, 118, 159, 166, 175, 204, 191, 192, 159, 155, 164, 107, 172, 176, 24, 188, 126, 192, 218, 197, 160, 112, 109, 119, 98, 86, 71, 0, 24, 94, 127, 137, 100, 163, 218, 194},
        {84, 99, 93, 96, 107, 139, 116, 104, 135, 142, 151, 181, 168, 174, 146, 143, 152, 100, 149, 159, 23, 168, 106, 168, 200, 173, 139, 89, 85, 96, 75, 81, 49, 24, 0, 104, 133, 127, 85, 143, 197, 170},
        {125, 132, 152, 147, 156, 164, 150, 109, 212, 229, 216, 232, 219, 186, 132, 122, 133, 71, 194, 163, 81, 264, 208, 251, 302, 236, 173, 149, 157, 179, 163, 60, 117, 94, 104, 0, 39, 100, 190, 241, 292, 246},
        {129, 132, 159, 151, 158, 156, 147, 103, 221, 241, 219, 229, 216, 172, 113, 102, 112, 63, 190, 147, 110, 281, 230, 260, 323, 238, 168, 156, 168, 192, 179, 65, 133, 127, 133, 39, 0, 81, 216, 259, 307, 253},
        {72, 67, 100, 90, 92, 78, 76, 36, 159, 184, 150, 153, 140, 90, 32, 22, 33, 33, 115, 66, 113, 231, 194, 197, 278, 166, 92, 99, 115, 142, 136, 54, 98, 137, 127, 100, 81, 0, 193, 214, 253, 187},
        {126, 139, 112, 122, 129, 169, 148, 160, 110, 99, 137, 176, 168, 205, 200, 202, 208, 173, 160, 200, 108, 100, 36, 126, 120, 156, 162, 111, 94, 79, 67, 158, 95, 100, 85, 190, 216, 193, 0, 74, 129, 137},
        {141, 148, 114, 126, 127, 163, 147, 178, 72, 46, 100, 137, 134, 193, 209, 215, 218, 205, 138, 197, 164, 26, 39, 64, 65, 111, 150, 116, 98, 72, 81, 195, 127, 163, 143, 241, 259, 214, 74, 0, 55, 80},
        {183, 186, 153, 163, 161, 191, 180, 218, 95, 69, 115, 143, 145, 214, 243, 250, 251, 249, 159, 224, 217, 30, 94, 64, 49, 115, 176, 155, 140, 115, 129, 243, 175, 218, 197, 292, 307, 253, 129, 55, 0, 81},
        {124, 122, 94, 101, 95, 115, 111, 153, 35, 38, 37, 62, 64, 135, 171, 179, 178, 191, 80, 147, 184, 75, 103, 19, 124, 34, 101, 97, 90, 74, 95, 190, 132, 194, 170, 246, 253, 187, 137, 80, 81, 0}
    };

    for (unsigned int i = 0; i < numVertices; i++)
        for (unsigned int j = i + 1; j < numVertices; j++) {
            GraphAddWeightedEdge(namedGraph->g, i, j, w[i][j]);
        }

    _writeDOT(namedGraph, "Swiss42Graph");

    return namedGraph;
}

// tsplib graph. Best solution: 2020
NamedGraph* CreateBays29Graph(void) {
    const unsigned int numVertices = 29;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    const double w[29][29] = {
        {  0, 107, 241, 190, 124,  80, 316,  76, 152, 157, 283, 133, 113, 297, 228, 129, 348, 276, 188, 150,  65, 341, 184,  67, 221, 169, 108,  45, 167},
        {107,   0, 148, 137,  88, 127, 336, 183, 134,  95, 254, 180, 101, 234, 175, 176, 265, 199, 182,  67,  42, 278, 271, 146, 251, 105, 191, 139,  79},
        {241, 148,   0, 374, 171, 259, 509, 317, 217, 232, 491, 312, 280, 391, 412, 349, 422, 356, 355, 204, 182, 435, 417, 292, 424, 116, 337, 273,  77},
        {190, 137, 374,   0, 202, 234, 222, 192, 248,  42, 117, 287,  79, 107,  38, 121, 152,  86,  68,  70, 137, 151, 239, 135, 137, 242, 165, 228, 205},
        {124,  88, 171, 202,   0,  61, 392, 202,  46, 160, 319, 112, 163, 322, 240, 232, 314, 287, 238, 155,  65, 366, 300, 175, 307,  57, 220, 121,  97},
        { 80, 127, 259, 234,  61,   0, 386, 141,  72, 167, 351,  55, 157, 331, 272, 226, 362, 296, 232, 164,  85, 375, 249, 147, 301, 118, 188,  60, 185},
        {316, 336, 509, 222, 392, 386,   0, 233, 438, 254, 202, 439, 235, 254, 210, 187, 313, 266, 154, 282, 321, 298, 168, 249,  95, 437, 190, 314, 435},
        { 76, 183, 317, 192, 202, 141, 233,   0, 213, 188, 272, 193, 131, 302, 233,  98, 344, 289, 177, 216, 141, 346, 108,  57, 190, 245,  43,  81, 243},
        {152, 134, 217, 248,  46,  72, 438, 213,   0, 206, 365,  89, 209, 368, 286, 278, 360, 333, 284, 201, 111, 412, 321, 221, 353,  72, 266, 132, 111},
        {157,  95, 232,  42, 160, 167, 254, 188, 206,   0, 159, 220,  57, 149,  80, 132, 193, 127, 100,  28,  95, 193, 241, 131, 169, 200, 161, 189, 163},
        {283, 254, 491, 117, 319, 351, 202, 272, 365, 159,   0, 404, 176, 106,  79, 161, 165, 141,  95, 187, 254, 103, 279, 215, 117, 359, 216, 308, 322},
        {133, 180, 312, 287, 112,  55, 439, 193,  89, 220, 404,   0, 210, 384, 325, 279, 415, 349, 285, 217, 138, 428, 310, 200, 354, 169, 241, 112, 238},
        {113, 101, 280,  79, 163, 157, 235, 131, 209,  57, 176, 210,   0, 186, 117,  75, 231, 165,  81,  85,  92, 230, 184,  74, 150, 208, 104, 158, 206},
        {297, 234, 391, 107, 322, 331, 254, 302, 368, 149, 106, 384, 186,   0,  69, 191,  59,  35, 125, 167, 255,  44, 309, 245, 169, 327, 246, 335, 288},
        {228, 175, 412,  38, 240, 272, 210, 233, 286,  80,  79, 325, 117,  69,   0, 122, 122,  56,  56, 108, 175, 113, 240, 176, 125, 280, 177, 266, 243},
        {129, 176, 349, 121, 232, 226, 187,  98, 278, 132, 161, 279,  75, 191, 122,   0, 244, 178,  66, 160, 161, 235, 118,  62,  92, 277,  55, 155, 275},
        {348, 265, 422, 152, 314, 362, 313, 344, 360, 193, 165, 415, 231,  59, 122, 244,   0,  66, 178, 198, 286,  77, 362, 287, 228, 358, 299, 380, 319},
        {276, 199, 356,  86, 287, 296, 266, 289, 333, 127, 141, 349, 165,  35,  56, 178,  66,   0, 112, 132, 220,  79, 296, 232, 181, 292, 233, 314, 253},
        {188, 182, 355,  68, 238, 232, 154, 177, 284, 100,  95, 285,  81, 125,  56,  66, 178, 112,   0, 128, 167, 169, 179, 120,  69, 283, 121, 213, 281},
        {150,  67, 204,  70, 155, 164, 282, 216, 201,  28, 187, 217,  85, 167, 108, 160, 198, 132, 128,   0,  88, 211, 269, 159, 197, 172, 189, 182, 135},
        { 65,  42, 182, 137,  65,  85, 321, 141, 111,  95, 254, 138,  92, 255, 175, 161, 286, 220, 167,  88,   0, 299, 229, 104, 236, 110, 149,  97, 108},
        {341, 278, 435, 151, 366, 375, 298, 346, 412, 193, 103, 428, 230,  44, 113, 235,  77,  79, 169, 211, 299,   0, 353, 289, 213, 371, 290, 379, 332},
        {184, 271, 417, 239, 300, 249, 168, 108, 321, 241, 279, 310, 184, 309, 240, 118, 362, 296, 179, 269, 229, 353,   0, 121, 162, 345,  80, 189, 342},
        { 67, 146, 292, 135, 175, 147, 249,  57, 221, 131, 215, 200,  74, 245, 176,  62, 287, 232, 120, 159, 104, 289, 121,   0, 154, 220,  41,  93, 218},
        {221, 251, 424, 137, 307, 301,  95, 190, 353, 169, 117, 354, 150, 169, 125,  92, 228, 181,  69, 197, 236, 213, 162, 154,   0, 352, 147, 247, 350},
        {169, 105, 116, 242,  57, 118, 437, 245,  72, 200, 359, 169, 208, 327, 280, 277, 358, 292, 283, 172, 110, 371, 345, 220, 352,   0, 265, 178,  39},
        {108, 191, 337, 165, 220, 188, 190,  43, 266, 161, 216, 241, 104, 246, 177,  55, 299, 233, 121, 189, 149, 290,  80,  41, 147, 265,   0, 124, 263},
        { 45, 139, 273, 228, 121,  60, 314,  81, 132, 189, 308, 112, 158, 335, 266, 155, 380, 314, 213, 182,  97, 379, 189,  93, 247, 178, 124,   0, 199},
        {167,  79,  77, 205,  97, 185, 435, 243, 111, 163, 322, 238, 206, 288, 243, 275, 319, 253, 281, 135, 108, 332, 342, 218, 350,  39, 263, 199,   0}
    };

    for (unsigned int i = 0; i < numVertices; i++)
        for (unsigned int j = i + 1; j < numVertices; j++)
            GraphAddWeightedEdge(namedGraph->g, i, j, w[i][j]);

    _writeDOT(namedGraph, "Bays29Graph");

    return namedGraph;
}

// tsplib graph: kroA100. Best solution: 21282
NamedGraph* CreateKroA100Graph(void) {
    const unsigned int numVertices = 100;
    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    const double coords[100][2] = {
        {1380,  939}, {2848,   96}, {3510, 1671}, { 457,  334}, {3888,  666},
        { 984,  965}, {2721, 1482}, {1286,  525}, {2716, 1432}, { 738, 1325},
        {1251, 1832}, {2728, 1698}, {3815,  169}, {3683, 1533}, {1247, 1945},
        { 123,  862}, {1234, 1946}, { 252, 1240}, { 611,  673}, {2576, 1676},
        { 928, 1700}, {  53,  857}, {1807, 1711}, { 274, 1420}, {2574,  946},
        { 178,   24}, {2678, 1825}, {1795,  962}, {3384, 1498}, {3520, 1079},
        {1256,   61}, {1424, 1728}, {3913,  192}, {3085, 1528}, {2573, 1969},
        { 463, 1670}, {3875,  598}, { 298, 1513}, {3479,  821}, {2542,  236},
        {3955, 1743}, {1323,  280}, {3447, 1830}, {2936,  337}, {1621, 1830},
        {3373, 1646}, {1393, 1368}, {3874, 1318}, { 938,  955}, {3022,  474},
        {2482, 1183}, {3854,  923}, { 376,  825}, {2519,  135}, {2945, 1622},
        { 953,  268}, {2628, 1479}, {2097,  981}, { 890, 1846}, {2139, 1806},
        {2421, 1007}, {2290, 1810}, {1115, 1052}, {2588,  302}, { 327,  265},
        { 241,  341}, {1917,  687}, {2991,  792}, {2573,  599}, {  19,  674},
        {3911, 1673}, { 872, 1559}, {2863,  558}, { 929, 1766}, { 839,  620},
        {3893,  102}, {2178, 1619}, {3822,  899}, { 378, 1048}, {1178,  100},
        {2599,  901}, {3416,  143}, {2961, 1605}, { 611, 1384}, {3113,  885},
        {2597, 1830}, {2586, 1286}, { 161,  906}, {1429,  134}, { 742, 1025},
        {1625, 1651}, {1187,  706}, {1787, 1009}, {  22,  987}, {3640,   43},
        {3756,  882}, { 776,  392}, {1724, 1642}, { 198, 1810}, {3950, 1558}
    };

    for (unsigned int i = 0; i < numVertices; i++)
        for (unsigned int j = i + 1; j < numVertices; j++) {
            double dist = _euclideanDistance(coords[i][0], coords[i][1], coords[j][0], coords[j][1]);
            GraphAddWeightedEdge(namedGraph->g, i, j, dist);
        }

    _writeDOT(namedGraph, "KroA100Graph");

    return namedGraph;
}

// tsplib graph. Best solution: 2579
NamedGraph* CreateA280Graph(void) {
    const unsigned int numVertices = 280;

    NamedGraph* namedGraph = NamedGraphCreate(numVertices);
    if (!namedGraph) return NULL;

    const double coords[280][2] = {
        {288, 149}, {288, 129}, {270, 133}, {256, 141}, {256, 157}, {246, 157}, {236, 169},
        {228, 169}, {228, 161}, {220, 169}, {212, 169}, {204, 169}, {196, 169}, {188, 169},
        {196, 161}, {188, 145}, {172, 145}, {164, 145}, {156, 145}, {148, 145}, {140, 145},
        {148, 169}, {164, 169}, {172, 169}, {156, 169}, {140, 169}, {132, 169}, {124, 169},
        {116, 161}, {104, 153}, {104, 161}, {104, 169}, {90, 165}, {80, 157}, {64, 157},
        {64, 165}, {56, 169}, {56, 161}, {56, 153}, {56, 145}, {56, 137}, {56, 129},
        {56, 121}, {40, 121}, {40, 129}, {40, 137}, {40, 145}, {40, 153}, {40, 161},
        {40, 169}, {32, 169}, {32, 161}, {32, 153}, {32, 145}, {32, 137}, {32, 129},
        {32, 121}, {32, 113}, {40, 113}, {56, 113}, {56, 105}, {48, 99}, {40, 99},
        {32, 97}, {32, 89}, {24, 89}, {16, 97}, {16, 109}, {8, 109}, {8, 97},
        {8, 89}, {8, 81}, {8, 73}, {8, 65}, {8, 57}, {16, 57}, {8, 49},
        {8, 41}, {24, 45}, {32, 41}, {32, 49}, {32, 57}, {32, 65}, {32, 73},
        {32, 81}, {40, 83}, {40, 73}, {40, 63}, {40, 51}, {44, 43}, {44, 35},
        {44, 27}, {32, 25}, {24, 25}, {16, 25}, {16, 17}, {24, 17}, {32, 17},
        {44, 11}, {56, 9}, {56, 17}, {56, 25}, {56, 33}, {56, 41}, {64, 41},
        {72, 41}, {72, 49}, {56, 49}, {48, 51}, {56, 57}, {56, 65}, {48, 63},
        {48, 73}, {56, 73}, {56, 81}, {48, 83}, {56, 89}, {56, 97}, {104, 97},
        {104, 105}, {104, 113}, {104, 121}, {104, 129}, {104, 137}, {104, 145}, {116, 145},
        {124, 145}, {132, 145}, {132, 137}, {140, 137}, {148, 137}, {156, 137}, {164, 137},
        {172, 125}, {172, 117}, {172, 109}, {172, 101}, {172, 93}, {172, 85}, {180, 85},
        {180, 77}, {180, 69}, {180, 61}, {180, 53}, {172, 53}, {172, 61}, {172, 69},
        {172, 77}, {164, 81}, {148, 85}, {124, 85}, {124, 93}, {124, 109}, {124, 125},
        {124, 117}, {124, 101}, {104, 89}, {104, 81}, {104, 73}, {104, 65}, {104, 49},
        {104, 41}, {104, 33}, {104, 25}, {104, 17}, {92, 9}, {80, 9}, {72, 9},
        {64, 21}, {72, 25}, {80, 25}, {80, 25}, {80, 41}, {88, 49}, {104, 57},
        {124, 69}, {124, 77}, {132, 81}, {140, 65}, {132, 61}, {124, 61}, {124, 53},
        {124, 45}, {124, 37}, {124, 29}, {132, 21}, {124, 21}, {120, 9}, {128, 9},
        {136, 9}, {148, 9}, {162, 9}, {156, 25}, {172, 21}, {180, 21}, {180, 29},
        {172, 29}, {172, 37}, {172, 45}, {180, 45}, {180, 37}, {188, 41}, {196, 49},
        {204, 57}, {212, 65}, {220, 73}, {228, 69}, {228, 77}, {236, 77}, {236, 69},
        {236, 61}, {228, 61}, {228, 53}, {236, 53}, {236, 45}, {228, 45}, {228, 37},
        {236, 37}, {236, 29}, {228, 29}, {228, 21}, {236, 21}, {252, 21}, {260, 29},
        {260, 37}, {260, 45}, {260, 53}, {260, 61}, {260, 69}, {260, 77}, {276, 77},
        {276, 69}, {276, 61}, {276, 53}, {284, 53}, {284, 61}, {284, 69}, {284, 77},
        {284, 85}, {284, 93}, {284, 101}, {288, 109}, {280, 109}, {276, 101}, {276, 93},
        {276, 85}, {268, 97}, {260, 109}, {252, 101}, {260, 93}, {260, 85}, {236, 85},
        {228, 85}, {228, 93}, {236, 93}, {236, 101}, {228, 101}, {228, 109}, {228, 117},
        {228, 125}, {220, 125}, {212, 117}, {204, 109}, {196, 101}, {188, 93}, {180, 93},
        {180, 101}, {180, 109}, {180, 117}, {180, 125}, {196, 145}, {204, 145}, {212, 145},
        {220, 145}, {228, 145}, {236, 145}, {246, 141}, {252, 125}, {260, 129}, {280, 133}
    };

    for (unsigned int i = 0; i < numVertices; i++)
        for (unsigned int j = i + 1; j < numVertices; j++) {
            double dist = _euclideanDistance(coords[i][0], coords[i][1], coords[j][0], coords[j][1]);
            GraphAddWeightedEdge(namedGraph->g, i, j, dist);
        }

    _writeDOT(namedGraph, "A280Graph");

    return namedGraph;
}

// Again, add your own!