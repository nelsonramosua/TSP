// LinearProgram.c - the linear programs behind Branch & Cut, solved by the dual simplex method. See LinearProgram.h.
//
// Each pivot is O(rows * columns): the whole tableau is kept, which is simple, and fast enough for a few hundred rows and a few thousand columns.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// The variables are one x per edge, between 0 and 1, and one slack per constraint: a.x - slack = rhs, with slack >= 0 (or slack = 0, for an equality).
// The tableau has one row per constraint, each with its basic variable written in terms of the nonbasic ones, which sit at one of their bounds.
//
// The dual simplex keeps the reduced costs right ("dual feasible": no nonbasic variable would lower the cost by leaving its bound), and works on the basic variables that are out of bounds.
// That suits Branch & Cut perfectly: neither a new constraint nor a changed bound disturbs the reduced costs, so each LP starts from the solution of the last one and takes just a few pivots.
//
// Rounding errors build up in the tableau, so its objective value proves nothing.
// LPBound() therefore goes back to the original data: *any* multipliers y >= 0 on the constraints give a valid lower bound (weak duality), and the final ones give a tight one.

// Resources used:
// Chvátal, "Linear Programming" (1983), chapters 8 and 10.
// Koberstein, "The Dual Simplex Method, Techniques for a fast and stable implementation" (2005).

#include "../../headers/LinearProgram.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FEASIBILITY 1e-7    // how far out of bounds a variable may be
#define PIVOT 1e-8          // smallest pivot
#define HARRIS 1e-9         // slack given to the reduced costs in the ratio test, to choose among more pivots

static double* row(const LP* lp, unsigned int i) { return lp->tableau + (size_t)i * lp->colCapacity; }

static double valueAtBound(const LP* lp, unsigned int j) { return lp->status[j] == AT_UPPER ? lp->upper[j] : lp->lower[j]; }

static int isInside(const uint64_t* set, unsigned int v) { return (int)(set[v / 64] >> (v % 64) & 1); }

unsigned int LPCoefficient(const LP* lp, const Constraint* c, unsigned int a, unsigned int b) {
    unsigned int count = 0;
    for (unsigned int k = 0; k < c->numSets; k++) {
        const uint64_t* set = c->sets + (size_t)k * lp->words;
        count += isInside(set, a) != isInside(set, b);
    }
    return count;
}

// ---- memory

static int resizeColumns(LP* lp, unsigned int capacity) {
    size_t old = lp->colCapacity;
    double* tableau = malloc((size_t)lp->rowCapacity * capacity * sizeof(double));
    if (!tableau) return 0;
    for (unsigned int i = 0; i < lp->rows; i++) memcpy(tableau + (size_t)i * capacity, lp->tableau + i * old, lp->cols * sizeof(double));
    free(lp->tableau);
    lp->tableau = tableau;
    lp->colCapacity = capacity;

    int ok = 1;
#define GROW(field) do { void* p = realloc(lp->field, capacity * sizeof(*lp->field)); if (p) lp->field = p; else ok = 0; } while (0)
    GROW(cost); GROW(lower); GROW(upper); GROW(reduced); GROW(status); GROW(rowOf); GROW(owner); GROW(edges);
#undef GROW
    return ok;
}

static int resizeRows(LP* lp, unsigned int capacity) {
    int ok = 1;
#define GROW(field, unit) do { void* p = realloc(lp->field, (size_t)capacity * (unit)); if (p) lp->field = p; else ok = 0; } while (0)
    GROW(tableau, lp->colCapacity * sizeof(double)); GROW(rhs, sizeof(double)); GROW(value, sizeof(double)); GROW(weight, sizeof(double));
    GROW(basis, sizeof(unsigned int)); GROW(constraints, sizeof(Constraint));
#undef GROW
    if (ok) lp->rowCapacity = capacity;
    return ok;
}

LP* LPCreate(unsigned int numCities, unsigned int numEdges, unsigned int (*edges)[2], const double* costs) {
    LP* lp = calloc(1, sizeof(LP));
    if (!lp) return NULL;
    lp->n = numCities;
    lp->words = (numCities + 63) / 64;
    lp->edgeColumn = malloc((size_t)numCities * numCities * sizeof(unsigned int));
    if (!lp->edgeColumn || !resizeColumns(lp, numEdges + 2 * numCities + 64) || !resizeRows(lp, 2 * numCities + 64)) { LPDestroy(&lp); return NULL; }
    for (size_t i = 0; i < (size_t)numCities * numCities; i++) lp->edgeColumn[i] = LP_NONE;

    for (unsigned int j = 0; j < numEdges; j++) {
        unsigned int a = edges[j][0], b = edges[j][1];
        lp->edges[j][0] = a; lp->edges[j][1] = b;
        lp->edgeColumn[(size_t)a * numCities + b] = lp->edgeColumn[(size_t)b * numCities + a] = j;
        lp->cost[j] = lp->reduced[j] = costs[j]; // no constraints yet
        lp->lower[j] = 0.0; lp->upper[j] = 1.0;
        lp->status[j] = costs[j] >= 0.0 ? AT_LOWER : AT_UPPER;
        lp->owner[j] = LP_NONE;
    }
    lp->cols = numEdges;
    return lp;
}

void LPDestroy(LP** p) {
    if (!p || !*p) return;
    LP* lp = *p;
    for (unsigned int i = 0; i < lp->rows; i++) free(lp->constraints[i].sets);
    free(lp->tableau); free(lp->cost); free(lp->lower); free(lp->upper); free(lp->reduced); free(lp->status); free(lp->rowOf); free(lp->owner);
    free(lp->edges); free(lp->edgeColumn); free(lp->rhs); free(lp->value); free(lp->weight); free(lp->basis); free(lp->constraints);
    free(lp);
    *p = NULL;
}

// ---- constraints

// values of the basic variables, from those of the nonbasic ones
static void computeValues(LP* lp) {
    memcpy(lp->value, lp->rhs, lp->rows * sizeof(double));
    for (unsigned int j = 0; j < lp->cols; j++) {
        if (lp->status[j] == BASIC) continue;
        double x = valueAtBound(lp, j);
        if (x == 0.0) continue;
        for (unsigned int i = 0; i < lp->rows; i++) lp->value[i] -= row(lp, i)[j] * x;
    }
}

int LPAddConstraint(LP* lp, const uint64_t* sets, unsigned int numSets, double rhs, int isEquality) {
    if (lp->cols == lp->colCapacity && !resizeColumns(lp, lp->colCapacity + lp->colCapacity / 4 + 64)) return 0;
    if (lp->rows == lp->rowCapacity && !resizeRows(lp, lp->rowCapacity + lp->rowCapacity / 2 + 64)) return 0;
    Constraint c = { malloc((size_t)numSets * lp->words * sizeof(uint64_t)), numSets, rhs, lp->cols, 0 };
    if (!c.sets) return 0;
    memcpy(c.sets, sets, (size_t)numSets * lp->words * sizeof(uint64_t));

    // the new row's basic variable is its own slack: slack - a.x = -rhs
    unsigned int r = lp->rows, slack = lp->cols;
    double* new = row(lp, r);
    for (unsigned int i = 0; i < r; i++) row(lp, i)[slack] = 0.0;
    for (unsigned int j = 0; j < slack; j++) new[j] = lp->owner[j] == LP_NONE ? -(double)LPCoefficient(lp, &c, lp->edges[j][0], lp->edges[j][1]) : 0.0;
    new[slack] = 1.0;
    lp->rhs[r] = -rhs;
    lp->constraints[r] = c;
    lp->cost[slack] = lp->reduced[slack] = lp->lower[slack] = 0.0;
    lp->upper[slack] = isEquality ? 0.0 : DBL_MAX;
    lp->status[slack] = BASIC;
    lp->rowOf[slack] = r;
    lp->owner[slack] = r;
    lp->basis[r] = slack;
    lp->weight[r] = 1.0;
    lp->cols++;

    // write the other basic variables out of it
    for (unsigned int i = 0; i < r; i++) {
        double factor = new[lp->basis[i]];
        if (factor == 0.0) continue;
        const double* from = row(lp, i);
        for (unsigned int j = 0; j < lp->cols; j++) new[j] -= factor * from[j];
        new[lp->basis[i]] = 0.0;
        lp->rhs[r] -= factor * lp->rhs[i];
    }
    lp->rows++;
    double x = lp->rhs[r];
    for (unsigned int j = 0; j < lp->cols; j++) if (lp->status[j] != BASIC) x -= new[j] * valueAtBound(lp, j);
    lp->value[r] = x;
    return 1;
}

static void deleteColumn(LP* lp, unsigned int j) {
    if (lp->owner[j] == LP_NONE) lp->edgeColumn[(size_t)lp->edges[j][0] * lp->n + lp->edges[j][1]] = lp->edgeColumn[(size_t)lp->edges[j][1] * lp->n + lp->edges[j][0]] = LP_NONE;
    unsigned int last = --lp->cols;
    if (j == last) return;
    for (unsigned int i = 0; i < lp->rows; i++) row(lp, i)[j] = row(lp, i)[last];
    lp->cost[j] = lp->cost[last]; lp->lower[j] = lp->lower[last]; lp->upper[j] = lp->upper[last]; lp->reduced[j] = lp->reduced[last];
    lp->status[j] = lp->status[last]; lp->rowOf[j] = lp->rowOf[last]; lp->owner[j] = lp->owner[last];
    lp->edges[j][0] = lp->edges[last][0]; lp->edges[j][1] = lp->edges[last][1];
    if (lp->status[j] == BASIC) lp->basis[lp->rowOf[j]] = j;
    if (lp->owner[j] == LP_NONE) lp->edgeColumn[(size_t)lp->edges[j][0] * lp->n + lp->edges[j][1]] = lp->edgeColumn[(size_t)lp->edges[j][1] * lp->n + lp->edges[j][0]] = j;
    else lp->constraints[lp->owner[j]].slack = j;
}

// The rows of the tableau and the constraints are numbered independently: all that ties them is that there are as many of each.
static void deleteConstraint(LP* lp, unsigned int c) {
    unsigned int slack = lp->constraints[c].slack, r = lp->rowOf[slack], last = lp->rows - 1;
    free(lp->constraints[c].sets);
    if (c != last) { lp->constraints[c] = lp->constraints[last]; lp->owner[lp->constraints[c].slack] = c; }
    if (r != last) {
        memcpy(row(lp, r), row(lp, last), lp->cols * sizeof(double));
        lp->rhs[r] = lp->rhs[last]; lp->value[r] = lp->value[last]; lp->weight[r] = lp->weight[last];
        lp->basis[r] = lp->basis[last];
        lp->rowOf[lp->basis[r]] = r;
    }
    lp->rows--;
    deleteColumn(lp, slack);
}

void LPDropLooseConstraints(LP* lp, unsigned int maxAge) {
    for (unsigned int c = 0; c < lp->rows;) {
        Constraint* k = &lp->constraints[c];
        int loose = lp->status[k->slack] == BASIC && lp->upper[k->slack] > 0.0 && lp->value[lp->rowOf[k->slack]] > 1e-6;
        k->age = loose ? k->age + 1 : 0;
        if (k->age > maxAge) deleteConstraint(lp, c);
        else c++;
    }
}

void LPDeleteFixedAtZero(LP* lp) {
    for (unsigned int j = 0; j < lp->cols;) {
        if (lp->owner[j] == LP_NONE && lp->upper[j] == 0.0 && lp->status[j] != BASIC) deleteColumn(lp, j);
        else j++;
    }
}

void LPSetBounds(LP* lp, unsigned int j, double lower, double upper) {
    double before = lp->status[j] == BASIC ? 0.0 : valueAtBound(lp, j);
    lp->lower[j] = lower;
    lp->upper[j] = upper;
    if (lp->status[j] == BASIC) return;
    lp->status[j] = lp->reduced[j] >= 0.0 ? AT_LOWER : AT_UPPER; // whichever keeps it dual feasible
    double change = valueAtBound(lp, j) - before;
    if (change != 0.0) for (unsigned int i = 0; i < lp->rows; i++) lp->value[i] -= row(lp, i)[j] * change;
}

// ---- dual simplex

static void eliminate(LP* lp, unsigned int r, unsigned int q) {
    double* pivotRow = row(lp, r);
    double inverse = 1.0 / pivotRow[q];
    for (unsigned int j = 0; j < lp->cols; j++) pivotRow[j] *= inverse;
    pivotRow[q] = 1.0;
    lp->rhs[r] *= inverse;
    for (unsigned int i = 0; i < lp->rows; i++) {
        double* other = row(lp, i);
        double factor = other[q];
        if (i == r || factor == 0.0) continue;
        if (fabs(factor) > 1e-13) {
            for (unsigned int j = 0; j < lp->cols; j++) other[j] -= factor * pivotRow[j];
            lp->rhs[i] -= factor * lp->rhs[r];
        }
        other[q] = 0.0;
    }
}

// recomputes the tableau from the original data, for the current basis; returns 0 if that is numerically singular
static int rebuild(LP* lp) {
    for (unsigned int c = 0; c < lp->rows; c++) {
        Constraint* k = &lp->constraints[c];
        double* to = row(lp, c);
        for (unsigned int j = 0; j < lp->cols; j++) to[j] = lp->owner[j] == LP_NONE ? -(double)LPCoefficient(lp, k, lp->edges[j][0], lp->edges[j][1]) : 0.0;
        to[k->slack] = 1.0;
        lp->rhs[c] = -k->rhs;
        lp->weight[c] = 1.0;
        lp->basis[c] = lp->status[k->slack] == BASIC ? k->slack : LP_NONE; // LP_NONE: free for some basic edge
        if (lp->basis[c] != LP_NONE) lp->rowOf[k->slack] = c;
    }
    int ok = 1;
    for (unsigned int j = 0; j < lp->cols; j++) {
        if (lp->status[j] != BASIC || lp->owner[j] != LP_NONE) continue;
        unsigned int r = LP_NONE;
        for (unsigned int i = 0; i < lp->rows; i++) if (lp->basis[i] == LP_NONE && (r == LP_NONE || fabs(row(lp, i)[j]) > fabs(row(lp, r)[j]))) r = i;
        if (r == LP_NONE || fabs(row(lp, r)[j]) < PIVOT) { ok = 0; break; }
        eliminate(lp, r, j);
        lp->basis[r] = j;
        lp->rowOf[j] = r;
    }
    if (!ok) { // start over from the slacks, which always work
        for (unsigned int j = 0; j < lp->cols; j++) lp->status[j] = lp->owner[j] == LP_NONE ? AT_LOWER : BASIC;
        return rebuild(lp);
    }
    memcpy(lp->reduced, lp->cost, lp->cols * sizeof(double));
    for (unsigned int i = 0; i < lp->rows; i++) {
        double c = lp->cost[lp->basis[i]];
        if (c == 0.0) continue;
        const double* from = row(lp, i);
        for (unsigned int j = 0; j < lp->cols; j++) lp->reduced[j] -= c * from[j];
    }
    lp->pivotsSinceRebuild = 0;
    return 1;
}

// moves the nonbasic edges whose reduced cost has the wrong sign to their other bound
static void restoreDualFeasibility(LP* lp) {
    for (unsigned int j = 0; j < lp->cols; j++) {
        if (lp->status[j] == BASIC || lp->owner[j] != LP_NONE) continue;
        if (lp->reduced[j] < 0.0) lp->status[j] = AT_UPPER;
        else if (lp->reduced[j] > 0.0) lp->status[j] = AT_LOWER;
    }
    computeValues(lp);
}

// One pass of the dual simplex. *objective grows with each pivot.
static LPStatus iterate(LP* lp, unsigned int maxPivots) {
    for (unsigned int pivots = 0; pivots < maxPivots; pivots++) {
        // leaving variable: the one most out of bounds, in proportion to its row's (approximate) length: dual Devex
        unsigned int r = LP_NONE;
        double worst = 0.0;
        for (unsigned int i = 0; i < lp->rows; i++) {
            unsigned int b = lp->basis[i];
            double violation = fmax(lp->lower[b] - lp->value[i], lp->value[i] - lp->upper[b]);
            if (violation > FEASIBILITY && violation * violation > worst * lp->weight[i]) { worst = violation * violation / lp->weight[i]; r = i; }
        }
        if (r == LP_NONE) return LP_OPTIMAL;

        unsigned int leaving = lp->basis[r];
        const double* pivotRow = row(lp, r);
        int up = lp->value[r] < lp->lower[leaving]; // it has to go up, to its lower bound
        double sign = up ? 1.0 : -1.0, target = up ? lp->lower[leaving] : lp->upper[leaving];

        // entering variable: the one whose reduced cost reaches 0 first (Harris: nearly first, but with a bigger pivot)
        double limit = DBL_MAX;
        for (unsigned int j = 0; j < lp->cols; j++) {
            if (lp->status[j] == BASIC || lp->lower[j] == lp->upper[j]) continue;
            double a = sign * pivotRow[j];
            if (lp->status[j] == AT_LOWER ? a < -PIVOT : a > PIVOT) limit = fmin(limit, (fabs(lp->reduced[j]) + HARRIS) / fabs(a));
        }
        if (limit == DBL_MAX) { lp->infeasibleRow = r; return LP_INFEASIBLE; }
        unsigned int q = LP_NONE;
        for (unsigned int j = 0; j < lp->cols; j++) {
            if (lp->status[j] == BASIC || lp->lower[j] == lp->upper[j]) continue;
            double a = sign * pivotRow[j];
            if ((lp->status[j] == AT_LOWER ? a < -PIVOT : a > PIVOT) && fabs(lp->reduced[j]) <= limit * fabs(a) && (q == LP_NONE || fabs(a) > fabs(pivotRow[q]))) q = j;
        }

        double pivot = pivotRow[q], step = (lp->value[r] - target) / pivot, enters = valueAtBound(lp, q) + step;
        double lengthOfR = lp->weight[r];
        for (unsigned int i = 0; i < lp->rows; i++) {
            if (i == r) continue;
            double a = row(lp, i)[q];
            lp->value[i] -= a * step;
            lp->weight[i] = fmax(lp->weight[i], a / pivot * (a / pivot) * lengthOfR);
        }
        lp->weight[r] = fmax(lengthOfR / (pivot * pivot), 1.0);
        lp->value[r] = enters;

        double theta = lp->reduced[q] / pivot;
        if (theta != 0.0) for (unsigned int j = 0; j < lp->cols; j++) lp->reduced[j] -= theta * pivotRow[j];
        lp->reduced[q] = 0.0;
        eliminate(lp, r, q);

        lp->status[leaving] = up ? AT_LOWER : AT_UPPER;
        lp->status[q] = BASIC;
        lp->basis[r] = q;
        lp->rowOf[q] = r;
        lp->pivotsSinceRebuild++;
    }
    return LP_PIVOT_LIMIT;
}

// Weak duality on the original data: with these costs and multipliers, no x within its bounds that satisfies the constraints costs less than this.
static double dualBound(const LP* lp, const double* y, int withCosts) {
    double bound = 0.0;
    for (unsigned int c = 0; c < lp->rows; c++) bound += y[c] * lp->constraints[c].rhs;
    for (unsigned int j = 0; j < lp->cols; j++) {
        if (lp->owner[j] != LP_NONE) continue;
        double d = withCosts ? lp->cost[j] : 0.0;
        for (unsigned int c = 0; c < lp->rows; c++) if (y[c] != 0.0) d -= y[c] * LPCoefficient(lp, &lp->constraints[c], lp->edges[j][0], lp->edges[j][1]);
        bound += d * (d > 0.0 ? lp->lower[j] : lp->upper[j]);
    }
    return bound;
}

double LPBound(const LP* lp) {
    double* y = malloc((lp->rows + 1) * sizeof(double));
    if (!y) return -DBL_MAX;
    for (unsigned int c = 0; c < lp->rows; c++) {
        unsigned int slack = lp->constraints[c].slack;
        y[c] = lp->status[slack] == BASIC ? 0.0 : lp->reduced[slack]; // the slack's column is minus the unit vector, so its reduced cost is y
        if (lp->upper[slack] > 0.0 && y[c] < 0.0) y[c] = 0.0;
    }
    double bound = dualBound(lp, y, 1);
    free(y);
    return bound;
}

// Farkas: the row on which the simplex got stuck combines the constraints into one that no x within the bounds satisfies. Check it on the original data.
static int provesInfeasible(const LP* lp) {
    double* y = malloc((lp->rows + 1) * sizeof(double));
    if (!y) return 0;
    const double* from = row(lp, lp->infeasibleRow);
    unsigned int leaving = lp->basis[lp->infeasibleRow];
    double sign = lp->value[lp->infeasibleRow] < lp->lower[leaving] ? -1.0 : 1.0;
    for (unsigned int c = 0; c < lp->rows; c++) {
        unsigned int slack = lp->constraints[c].slack;
        y[c] = -sign * from[slack];
        if (lp->upper[slack] > 0.0 && y[c] < 0.0) y[c] = 0.0;
    }
    double bound = dualBound(lp, y, 0);
    free(y);
    return bound > 1e-6;
}

LPStatus LPSolve(LP* lp, unsigned int maxPivots) {
    for (int attempt = 0; attempt < 3; attempt++) {
        if (attempt > 0 || lp->pivotsSinceRebuild > 2000) rebuild(lp);
        restoreDualFeasibility(lp);
        LPStatus status = iterate(lp, maxPivots);
        if (status == LP_INFEASIBLE) { if (provesInfeasible(lp)) return status; continue; }
        if (status == LP_PIVOT_LIMIT) return status;

        // does the tableau still agree with the original data?
        double objective = 0.0;
        for (unsigned int j = 0; j < lp->cols; j++) if (lp->cost[j] != 0.0) objective += lp->cost[j] * LPValue(lp, j);
        if (fabs(objective - LPBound(lp)) <= 1e-6 * (1.0 + fabs(objective))) return LP_OPTIMAL;
    }
    return LP_PIVOT_LIMIT; // numerical trouble: whoever called can still trust LPBound(), and branch
}

double LPValue(const LP* lp, unsigned int j) { return lp->status[j] == BASIC ? lp->value[lp->rowOf[j]] : valueAtBound(lp, j); }
