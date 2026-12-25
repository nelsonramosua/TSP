// OneTree.h - rules out edges with the Held-Karp 1-tree bound (see BranchAndBoundOneTree.c).
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#ifndef _ONE_TREE_H_
#define _ONE_TREE_H_

#include "Graph.h"

// Marks in useful[] (n*n, symmetric) the edges that a tour cheaper than upperBound may have; typically a few times n.
// Returns 1; 0 if there is no such tour, which proves upperBound optimal; -1 if out of memory. Needs n >= 4.
int OneTree_UsefulEdges(const Graph* g, double upperBound, unsigned char* useful);

#endif // _ONE_TREE_H_
