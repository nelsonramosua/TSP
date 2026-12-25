// test_parser.c - the reader of TSPLIB files: every format, and malformed files.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "tests.h"
#include <unistd.h>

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

void testParser(void) {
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
