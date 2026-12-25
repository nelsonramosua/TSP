// TSPLIB.h - reads TSPLIB instance files (.tsp, and .vrp for the CVRP solver).
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// Supported: TYPE TSP / CVRP (symmetric), with
//   EDGE_WEIGHT_TYPE   EUC_2D, CEIL_2D, MAN_2D, MAX_2D, GEO, ATT, EXPLICIT
//   EDGE_WEIGHT_FORMAT FULL_MATRIX, UPPER_ROW, LOWER_ROW, UPPER_DIAG_ROW, LOWER_DIAG_ROW
// Anything else is rejected with a message on stderr rather than silently misread.

// Resources used:
// http://comopt.ifi.uni-heidelberg.de/software/TSPLIB95/tsp95.pdf (format and distance functions)

#ifndef _TSPLIB_H_
#define _TSPLIB_H_

#include "NamedGraph.h"

#define TSPLIB_MAX_DIMENSION 5000 // the graph is complete: memory is O(N^2)

typedef struct _TSPLIBInstance {
    char name[64];
    unsigned int dimension;
    NamedGraph* graph;      // complete, undirected, weighted
    double* x;              // node coordinates, or NULL if the file has none
    double* y;

    // CVRP only (demand == NULL for a plain TSP)
    unsigned int capacity;
    unsigned int* demand;
    unsigned int depot;     // 0-based
} TSPLIBInstance;

// Returns NULL (with a message on stderr) if the file cannot be read or is malformed.
TSPLIBInstance* TSPLIBRead(const char* path);
void TSPLIBDestroy(TSPLIBInstance** p);

#endif // _TSPLIB_H_