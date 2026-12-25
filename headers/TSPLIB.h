// TSPLIB.h - reads instance files: TSPLIB (.tsp, .atsp, and .vrp for the CVRP solver) and Solomon (.txt: CVRP with time windows).
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// Supported: TYPE TSP, CVRP and ATSP (whose graph is directed), with
//   EDGE_WEIGHT_TYPE   EUC_2D, CEIL_2D, MAN_2D, MAX_2D, GEO, ATT, EXPLICIT
//   EDGE_WEIGHT_FORMAT FULL_MATRIX, UPPER_ROW, LOWER_ROW, UPPER_DIAG_ROW, LOWER_DIAG_ROW
// Anything else is rejected with a message on stderr rather than silently misread.

// Resources used:
// http://comopt.ifi.uni-heidelberg.de/software/TSPLIB95/tsp95.pdf (format and distance functions)
// https://www.sintef.no/projectweb/top/vrptw/ (Solomon's instances)

#ifndef _TSPLIB_H_
#define _TSPLIB_H_

#include "NamedGraph.h"

#ifndef TSPLIB_MAX_DIMENSION // the fuzzer uses a small one
#define TSPLIB_MAX_DIMENSION 5000 // the graph is complete: memory is O(N^2)
#endif

typedef struct _TSPLIBInstance {
    char name[64];
    unsigned int dimension;
    NamedGraph* graph;      // complete, weighted; undirected unless isAsymmetric
    int isAsymmetric;       // ATSP
    double* x;              // node coordinates, or NULL if the file has none
    double* y;

    // CVRP only (demand == NULL for a plain TSP)
    unsigned int capacity;
    unsigned int* demand;
    unsigned int depot;     // 0-based

    // time windows only (NULL otherwise): when service at each node may start, and how long it takes. Travel time equals distance.
    double* ready;
    double* due;
    double* service;
} TSPLIBInstance;

// Returns NULL (with a message on stderr) if the file cannot be read or is malformed.
TSPLIBInstance* TSPLIBRead(const char* path);

// Solomon's format for the VRP with time windows. Distances are real numbers, not rounded.
TSPLIBInstance* SolomonRead(const char* path);

void TSPLIBDestroy(TSPLIBInstance** p);

#endif // _TSPLIB_H_