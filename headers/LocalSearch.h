// LocalSearch.h - a tour that can be improved, kicked and rolled back: the engine shared by Lin-Kernighan, ILS, GRASP, ISPO and the genetic algorithm.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#ifndef _LOCAL_SEARCH_H_
#define _LOCAL_SEARCH_H_

#include "Graph.h"
#include "NeighbourList.h"

#include <stddef.h>

typedef struct { unsigned int from, to; } Range;

typedef struct _LocalSearch {
    unsigned int n;
    double* D;                  // missing edges hold a large finite penalty, so that sums of edges stay meaningful
    double penalty;             // that penalty: more than any tour made of real edges
    NeighbourList* nl;
    unsigned int* tour;         // the current tour (read it freely; change it only through the functions below)
    unsigned int* pos;          // pos[tour[i]] == i
    unsigned int* queue;        // circular work queue of cities whose surroundings changed
    unsigned char* queued;
    unsigned int qHead, qCount;
    Range* journal;             // reversals since the last checkpoint
    size_t jCount, jCapacity;
    int outOfMemory;            // the tour is still valid, but the search stopped early
    int traced;                 // set it to report every improving move of the descents that follow (see Trace.h)
} LocalSearch;

// Returns NULL on failure, or if the graph has fewer than 4 vertices (it then has at most one distinct tour).
LocalSearch* LocalSearchCreate(const Graph* g);
void LocalSearchDestroy(LocalSearch** p);

// Loads a permutation of the vertices, with every city queued for improvement. Returns its cost (missing edges cost `penalty`).
double LocalSearchSetTour(LocalSearch* s, const unsigned int* path);

// Lin-Kernighan + Or-Opt moves around the queued cities until none improves. Returns the total gain (>= 0).
double LocalSearchDescend(LocalSearch* s);

// Exchanges two short adjacent stretches of the tour and queues their ends. Uses rand(). Returns the change in cost.
double LocalSearchKick(LocalSearch* s);

// Rollback returns to the tour as it was at the last checkpoint (or SetTour).
void LocalSearchCheckpoint(LocalSearch* s);
void LocalSearchRollback(LocalSearch* s);

// The current tour's cost, summed afresh from the graph's edges, or DBL_MAX if it uses a missing one.
double LocalSearchCost(const LocalSearch* s);

#endif // _LOCAL_SEARCH_H_