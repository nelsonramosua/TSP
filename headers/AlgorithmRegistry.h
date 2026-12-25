// AlgorithmRegistry.h - every TSP algorithm behind one signature, looked up by a short id.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// Used by the comparison driver, the command line tool, the tests and the web demo. To add a new algorithm to all of them, add one line to AlgorithmRegistry.c.

#ifndef _ALGORITHM_REGISTRY_H_
#define _ALGORITHM_REGISTRY_H_

#include "../TravelingSalesmanProblem.h"

typedef struct {
    const char* id;             // what you type: "lk"
    const char* name;           // what is displayed: "Lin-Kernighan"
    int isExact;
    int isStochastic;           // uses rand(): worth running several times
    unsigned int maxVertices;   // too slow above this (0 = no limit)
    int takesDigraphs;          // also solves the asymmetric TSP
    Tour* (*solve)(const Graph* g);
    Tour* (*solveFor)(const Graph* g, double seconds); // one run that makes use of all the time given; NULL if it can only be restarted
} Algorithm;

extern const Algorithm ALGORITHMS[];
extern const unsigned int NUM_ALGORITHMS;

const Algorithm* AlgorithmFind(const char* id); // NULL if unknown

#endif // _ALGORITHM_REGISTRY_H_