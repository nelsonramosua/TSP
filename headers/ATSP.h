// ATSP.h - the asymmetric TSP, where going from a to b may not cost the same as from b to a (one-way streets, climbs, wind).
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// The other solvers assume symmetry: most of their moves reverse part of the tour, which here changes the cost of every edge in it.
// (NearestNeighbour_FindTour is an exception: it also works on digraphs.)

#ifndef _ATSP_H_
#define _ATSP_H_

#include "../TravelingSalesmanProblem.h"

#define ATSP_MULTIPLIER 1000     // # kicks = ATSP_MULTIPLIER * numVertices
#define ATSP_NEIGHBOURS 8       // candidate successors per vertex
#define ATSP_TEMPERATURE 1.0    // initial temperature, in average edges; it falls to 1% of that
#define ATSP_KICK_LENGTH 15     // longest of the three stretches a kick rearranges

// g is a weighted digraph. seconds > 0 replaces the number of kicks by a time limit. Uses rand().
Tour* ATSP_IteratedLocalSearch(const Graph* g, double seconds);

#endif // _ATSP_H_