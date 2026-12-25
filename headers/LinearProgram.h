// LinearProgram.h - linear programs over the edges of a graph, for Branch & Cut.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// Minimises the cost of x, with 0 <= x[e] <= 1 for each edge e, subject to constraints that all have one form:
//     x(cut(S1)) + x(cut(S2)) + ... >= rhs
// where S1, S2... are sets of cities, and cut(S) is the edges with one end in S.
// Degree, subtour, blossom and comb constraints can all be written like this, so a constraint is stored as its sets, and its coefficient at any edge is the number of sets that the edge crosses.

#ifndef _LINEAR_PROGRAM_H_
#define _LINEAR_PROGRAM_H_

#include <stdint.h>
#include <limits.h>

#define LP_NONE UINT_MAX

typedef enum { LP_OPTIMAL, LP_INFEASIBLE, LP_PIVOT_LIMIT } LPStatus;
enum { BASIC, AT_LOWER, AT_UPPER };

typedef struct {
    uint64_t* sets;         // numSets bitmaps of `words` words each
    unsigned int numSets;
    double rhs;
    unsigned int slack;     // column of its slack variable
    unsigned int age;       // for how many solutions it has been loose
} Constraint;

typedef struct {
    unsigned int n, words;              // cities, and 64-bit words in a set of them
    unsigned int rows, cols, rowCapacity, colCapacity;
    double* tableau;                    // rowCapacity * colCapacity

    // per column: an edge, or a slack
    double *cost, *lower, *upper, *reduced;
    unsigned char* status;              // BASIC, AT_LOWER, AT_UPPER
    unsigned int* rowOf;                // if basic
    unsigned int* owner;                // the slack's constraint; LP_NONE for an edge
    unsigned int (*edges)[2];
    unsigned int* edgeColumn;           // n*n: column of edge (a,b), or LP_NONE. Columns move when others are deleted!

    // per row
    double *rhs, *value, *weight;       // value: that of the basic variable
    unsigned int* basis;

    Constraint* constraints;            // as many as rows
    unsigned int pivotsSinceRebuild, infeasibleRow;
} LP;

LP* LPCreate(unsigned int numCities, unsigned int numEdges, unsigned int (*edges)[2], const double* costs); // no constraints yet
void LPDestroy(LP** p);

int LPAddConstraint(LP* lp, const uint64_t* sets, unsigned int numSets, double rhs, int isEquality); // returns 0 if out of memory
unsigned int LPCoefficient(const LP* lp, const Constraint* c, unsigned int a, unsigned int b);
void LPSetBounds(LP* lp, unsigned int column, double lower, double upper);

// Deletes the constraints that were loose in the last maxAge calls. (Never the equalities.)
void LPDropLooseConstraints(LP* lp, unsigned int maxAge);
void LPDeleteFixedAtZero(LP* lp); // deletes the edges whose upper bound is 0

// Solves it starting from the last solution. LP_INFEASIBLE is certain: it was checked on the original data.
LPStatus LPSolve(LP* lp, unsigned int maxPivots);
double LPValue(const LP* lp, unsigned int column);

// A valid lower bound, whatever LPSolve returned (but LP_INFEASIBLE), computed from the original data.
double LPBound(const LP* lp);

#endif // _LINEAR_PROGRAM_H_