// PrimMST.h - minimum spanning tree, by Prim's algorithm. Implemented in implementations/mst/Prim_MST.c.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#ifndef _PRIM_MST_H_
#define _PRIM_MST_H_

#include "Graph.h"

// The tree itself, for a weighted, undirected graph. The caller destroys it. NULL on failure, or with fewer than 2 vertices.
Graph* MST_PrimGraph(const Graph* g);

// Only its cost; -1 on failure.
double Prim_CalculateMSTCost(const Graph* g);

#endif // _PRIM_MST_H_
