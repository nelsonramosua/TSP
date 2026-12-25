// BranchAndCut.c - Solves TSP exactly by linear programming: Branch & Cut.
//
// Exponential in the worst case. In practice the strongest exact method here, by far.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// Give each edge a variable x, 1 if the tour uses it and 0 if not, and ask for the cheapest x with degree 2 at every city.
// Allowing fractions makes that a linear program, which is easy to solve, and whose optimum can only be cheaper than the best tour: a lower bound.
//
// Its solution is seldom a tour. So we look for an inequality that every tour satisfies but this x does not, add it, and solve again: a *cut*. Three kinds are used:
//   - Subtour: any set S of cities is entered and left, x(cut(S)) >= 2. The violated ones are found exactly, as minimum cuts (Stoer & Wagner).
//   - Blossom: a set H (the handle), and an odd number k >= 3 of disjoint edges leaving it (the teeth): x(cut(H)) + sum of x(cut(tooth)) >= 3k + 1.
//   - Comb: the same with bigger teeth, each of them partly in H and partly out.
//     Blossoms and combs are searched for heuristically, around the connected pieces of the fractional edges.
//
// When no more cuts are found, take an edge with fractional x and solve two cases, x = 0 and x = 1 (*branching*). A case whose bound reaches the best tour known is finished.
//
// Two things keep the linear programs small. Iterated Local Search first finds a very good tour, normally the best one, so all that is left is to prove it;
// and any edge that provably is not in a better tour is left out, first by the 1-tree bound (OneTree.h) and then by reduced costs.

// Resources used:
// Dantzig, Fulkerson & Johnson, "Solution of a Large-Scale Traveling-Salesman Problem" (1954).
// Padberg & Rinaldi, "A Branch-and-Cut Algorithm for the Resolution of Large-Scale Symmetric Traveling Salesman Problems" (1991).
// Applegate, Bixby, Chvátal & Cook, "The Traveling Salesman Problem: A Computational Study" (2006).

#include "../../TravelingSalesmanProblem.h"
#include "../../headers/DistanceMatrix.h"
#include "../../headers/LinearProgram.h"
#include "../../headers/OneTree.h"
#include "../../headers/Trace.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ZERO 1e-6               // an x this close to 0 or 1 is taken to be there
#define VIOLATION 1e-3          // cuts violated by less than this are not worth adding
#define MAX_CUTS_PER_ROUND 60
#define MAX_AGE 8               // solutions for which a constraint may be loose before it is dropped
#define MAX_PIVOTS 20000        // per linear program
#define STALL_ROUNDS 6          // give up on cuts, and branch, after this many rounds with little progress...
#define STALL_PROGRESS 0.01     // ...less than this share of the gap still to close, each
#define PROBES 6                // edges tried out before choosing which to branch on...
#define PROBE_PIVOTS 40         // ...with this many pivots for each case

typedef struct {
    unsigned int n, words;
    const double* D;
    LP* lp;
    double best;                // the incumbent's cost
    unsigned int* bestPath;
    double minImprovement;      // a better tour is better by at least this (1 when every weight is an integer)
    int failed;                 // out of memory

    // the current x > ZERO
    double* x;                  // n*n
    unsigned int *support, *supportCount; // support[v*n ..]: neighbours of v

    // scratch
    double* w;                  // n*n
    double* key;
    unsigned int *stack, *label, *member, *next, *last;
    uint64_t* sets;             // (n + 1) sets
    unsigned int added;         // cuts added this round
} Search;

static int isIn(const uint64_t* set, unsigned int v) { return (int)(set[v / 64] >> (v % 64) & 1); }
static void put(uint64_t* set, unsigned int v) { set[v / 64] |= (uint64_t)1 << (v % 64); }
static void clear(const Search* s, uint64_t* set) { memset(set, 0, s->words * sizeof(uint64_t)); }

// no tour that costs at least this much is of interest
static int prunes(const Search* s, double bound) { return bound > s->best - s->minImprovement + 1e-7 * (1.0 + fabs(s->best)); }

// ---------------------------------------------------------------- cuts

// x(cut(set))
static double crossing(const Search* s, const uint64_t* set) {
    double sum = 0.0;
    for (unsigned int v = 0; v < s->n; v++) {
        if (!isIn(set, v)) continue;
        for (unsigned int k = 0; k < s->supportCount[v]; k++) {
            unsigned int u = s->support[(size_t)v * s->n + k];
            if (!isIn(set, u)) sum += s->x[(size_t)v * s->n + u];
        }
    }
    return sum;
}

// adds the constraint x(cut(sets[0])) + ... >= rhs, unless it is already there
static void addCut(Search* s, const uint64_t* sets, unsigned int numSets, double rhs) {
    const LP* lp = s->lp;
    size_t size = (size_t)numSets * s->words * sizeof(uint64_t);
    for (unsigned int c = 0; c < lp->rows; c++) if (lp->constraints[c].numSets == numSets && !memcmp(lp->constraints[c].sets, sets, size)) return;
    if (!LPAddConstraint(s->lp, sets, numSets, rhs, 0)) s->failed = 1;
    else s->added++;
}

// the same set or its complement, whichever does not have city 0, so that equal cuts look equal
static void addSubtour(Search* s, uint64_t* set) {
    if (isIn(set, 0)) {
        uint64_t* other = set; // in place
        for (unsigned int k = 0; k < s->words; k++) other[k] = ~other[k];
        if (s->n % 64) other[s->words - 1] &= ((uint64_t)1 << (s->n % 64)) - 1;
    }
    addCut(s, set, 1, 2.0);
}

// Labels the connected components of the edges with low < x < high. Returns how many there are.
static unsigned int components(Search* s, double low, double high) {
    unsigned int count = 0;
    for (unsigned int v = 0; v < s->n; v++) s->label[v] = LP_NONE;
    for (unsigned int v = 0; v < s->n; v++) {
        if (s->label[v] != LP_NONE) continue;
        unsigned int top = 0;
        s->stack[top++] = v;
        s->label[v] = count;
        while (top > 0) {
            unsigned int a = s->stack[--top];
            for (unsigned int k = 0; k < s->supportCount[a]; k++) {
                unsigned int b = s->support[(size_t)a * s->n + k];
                double x = s->x[(size_t)a * s->n + b];
                if (s->label[b] == LP_NONE && x > low && x < high) { s->label[b] = count; s->stack[top++] = b; }
            }
        }
        count++;
    }
    return count;
}

// Subtour cuts. If x falls apart, its pieces; otherwise the cuts below 2 that come up in Stoer & Wagner's algorithm, O(N^3), which include the minimum one.
static void cutSubtours(Search* s) {
    unsigned int n = s->n, pieces = components(s, ZERO, DBL_MAX);
    if (pieces > 1) {
        for (unsigned int c = 0; c < pieces && s->added < MAX_CUTS_PER_ROUND; c++) {
            clear(s, s->sets);
            for (unsigned int v = 0; v < n; v++) if (s->label[v] == c) put(s->sets, v);
            addSubtour(s, s->sets);
        }
        return;
    }

    // member[]: the cities not merged into another one; next[] / last[] list those merged into each
    unsigned int left = n;
    memcpy(s->w, s->x, (size_t)n * n * sizeof(double));
    for (unsigned int v = 0; v < n; v++) { s->member[v] = v; s->next[v] = LP_NONE; s->last[v] = v; }
    while (left > 1 && s->added < MAX_CUTS_PER_ROUND) {
        // add cities one by one, always the one most tightly joined to those already in
        for (unsigned int i = 0; i < left; i++) s->key[s->member[i]] = 0.0;
        unsigned int previous = LP_NONE, current = LP_NONE, position = 0, out = left;
        while (out > 0) {
            unsigned int pick = 0;
            for (unsigned int i = 1; i < out; i++) if (s->key[s->member[i]] > s->key[s->member[pick]]) pick = i;
            previous = current;
            current = s->member[pick];
            out--;
            s->member[pick] = s->member[out]; s->member[out] = current; // those already in are kept at the end
            position = out;
            const double* from = s->w + (size_t)current * n;
            for (unsigned int i = 0; i < out; i++) s->key[s->member[i]] += from[s->member[i]];
        }
        // the last one, on its own against all others, is a minimum cut between the last two
        if (s->key[current] < 2.0 - VIOLATION) {
            clear(s, s->sets);
            for (unsigned int v = current; v != LP_NONE; v = s->next[v]) put(s->sets, v);
            addSubtour(s, s->sets);
        }
        // merge it into the one before
        s->next[s->last[previous]] = current;
        s->last[previous] = s->last[current];
        for (unsigned int i = 0; i < left; i++) {
            unsigned int v = s->member[i];
            if (v == previous || v == current) continue;
            double sum = s->w[(size_t)previous * n + v] + s->w[(size_t)current * n + v];
            s->w[(size_t)previous * n + v] = s->w[(size_t)v * n + previous] = sum;
        }
        s->member[position] = s->member[--left];
    }
}

// Best blossom with the handle in sets[0]: which edges leaving it should be teeth? Those with x > 1/2, but an odd number of them.
static void cutBlossom(Search* s) {
    unsigned int n = s->n, teeth = 0;
    uint64_t* handle = s->sets;
    for (;;) {
        // each city may be in one tooth only. If two teeth meet outside the handle, the handle with that city, and without those teeth, is at least as good
        teeth = 0;
        unsigned int flipA = LP_NONE, flipB = LP_NONE, conflict = LP_NONE;
        double flipCost = DBL_MAX;
        for (unsigned int v = 0; v < n; v++) s->label[v] = LP_NONE; // of a city outside: its partner in the handle
        for (unsigned int a = 0; a < n; a++) {
            if (!isIn(handle, a)) continue;
            for (unsigned int k = 0; k < s->supportCount[a]; k++) {
                unsigned int b = s->support[(size_t)a * n + k];
                if (isIn(handle, b)) continue;
                double x = s->x[(size_t)a * n + b];
                if (x > 0.5) {
                    if (s->label[b] != LP_NONE) conflict = b;
                    s->label[b] = a;
                    teeth++;
                }
                if (fabs(x - 0.5) < flipCost) { flipCost = fabs(x - 0.5); flipA = a; flipB = b; }
            }
        }
        if (conflict != LP_NONE) { put(handle, conflict); continue; }
        if (teeth % 2 == 0 && flipA != LP_NONE) {
            if (s->label[flipB] == flipA) { s->label[flipB] = LP_NONE; teeth--; }
            else if (s->label[flipB] == LP_NONE) { s->label[flipB] = flipA; teeth++; }
            else return;
        }
        break;
    }
    if (teeth < 3 || teeth % 2 == 0) return;

    unsigned int count = 1;
    double sum = crossing(s, handle);
    for (unsigned int b = 0; b < n; b++) {
        unsigned int a = s->label[b];
        if (a == LP_NONE) continue;
        for (unsigned int k = 1; k < count; k++) if (isIn(s->sets + (size_t)k * s->words, a)) return; // two teeth meet inside the handle
        uint64_t* tooth = s->sets + (size_t)count++ * s->words;
        clear(s, tooth);
        put(tooth, a); put(tooth, b);
        sum += crossing(s, tooth);
    }
    if (sum < 3.0 * teeth + 1.0 - VIOLATION) addCut(s, s->sets, count, 3.0 * teeth + 1.0);
}

// Combs whose teeth are tight sets: sets of 2 or more cities with x(cut) close to 2, as found among the constraints that are tight now, and the edges with x close to 1.
static void cutComb(Search* s) {
    const LP* lp = s->lp;
    const uint64_t* handle = s->sets;
    unsigned int count = 1, words = s->words;
    double sum = crossing(s, handle);
    uint64_t* used = s->sets + (size_t)s->n * words;
    clear(s, used);

    for (int pass = 0; pass < 2; pass++) // bigger teeth first
        for (unsigned int c = 0; c < (pass ? s->n : lp->rows); c++) {
            unsigned int choices = pass ? s->supportCount[c] : 1;
            for (unsigned int k = 0; k < choices; k++) {
                if (count == s->n) return;
                uint64_t* tooth = s->sets + (size_t)count * words;
                if (!pass) {
                    const Constraint* con = &lp->constraints[c];
                    if (con->numSets != 1 || lp->upper[con->slack] == 0.0 || LPValue(lp, con->slack) > 0.1) continue;
                    memcpy(tooth, con->sets, words * sizeof(uint64_t));
                    // the set or its complement: take the one with fewer cities
                    unsigned int size = 0;
                    for (unsigned int v = 0; v < s->n; v++) size += (unsigned int)isIn(tooth, v);
                    if (size > s->n / 2) {
                        for (unsigned int i = 0; i < words; i++) tooth[i] = ~tooth[i];
                        if (s->n % 64) tooth[words - 1] &= ((uint64_t)1 << (s->n % 64)) - 1;
                    }
                } else {
                    unsigned int b = s->support[(size_t)c * s->n + k];
                    if (!isIn(handle, c) || isIn(handle, b) || s->x[(size_t)c * s->n + b] < 0.9) continue;
                    clear(s, tooth);
                    put(tooth, c); put(tooth, b);
                }
                uint64_t inside = 0, outside = 0, clash = 0;
                for (unsigned int i = 0; i < words; i++) { inside |= tooth[i] & handle[i]; outside |= tooth[i] & ~handle[i]; clash |= tooth[i] & used[i]; }
                if (!inside || !outside || clash) continue;
                for (unsigned int i = 0; i < words; i++) used[i] |= tooth[i];
                sum += crossing(s, tooth);
                count++;
            }
        }
    unsigned int teeth = count - 1;
    if (teeth % 2 == 0 && teeth > 0) { // leave the last one out
        sum -= crossing(s, s->sets + (size_t)teeth * words);
        teeth--;
    }
    if (teeth >= 3 && sum < 3.0 * teeth + 1.0 - VIOLATION) addCut(s, s->sets, teeth + 1, 3.0 * teeth + 1.0);
}

// Tries, as handles, the pieces that x falls into when only its clearly fractional edges are kept, for several ideas of "clearly".
static void cutBlossomsAndCombs(Search* s) {
    static const double range[][2] = { {ZERO, 1.0 - ZERO}, {0.1, 1.0 - ZERO}, {0.2, 1.0 - ZERO}, {0.3, 1.0 - ZERO}, {ZERO, 0.9}, {0.1, 0.8}, {0.4, 1.0 - ZERO}, {ZERO, 0.7} };
    unsigned int n = s->n;
    unsigned int* piece = malloc(n * sizeof(unsigned int));
    if (!piece) { s->failed = 1; return; }
    for (size_t r = 0; r < sizeof(range) / sizeof(range[0]) && !s->failed; r++) {
        unsigned int pieces = components(s, range[r][0], range[r][1]);
        memcpy(piece, s->label, n * sizeof(unsigned int));
        for (unsigned int c = 0; c < pieces && s->added < MAX_CUTS_PER_ROUND && !s->failed; c++) {
            unsigned int size = 0;
            for (unsigned int v = 0; v < n; v++) size += piece[v] == c;
            if (size < 3 || size > n - 3) continue;
            for (int comb = 0; comb < 2; comb++) {
                clear(s, s->sets);
                for (unsigned int v = 0; v < n; v++) if (piece[v] == c) put(s->sets, v);
                if (comb) cutComb(s);
                else cutBlossom(s);
            }
        }
    }
    free(piece);
}

// ---------------------------------------------------------------- branching

// copies x out of the linear program; returns whether it is integral
static int readSolution(Search* s) {
    unsigned int n = s->n;
    int integral = 1;
    memset(s->x, 0, (size_t)n * n * sizeof(double));
    memset(s->supportCount, 0, n * sizeof(unsigned int));
    for (unsigned int j = 0; j < s->lp->cols; j++) {
        if (s->lp->owner[j] != LP_NONE) continue;
        double x = LPValue(s->lp, j);
        if (x <= ZERO) continue;
        if (x < 1.0 - ZERO) integral = 0;
        unsigned int a = s->lp->edges[j][0], b = s->lp->edges[j][1];
        s->x[(size_t)a * n + b] = s->x[(size_t)b * n + a] = x;
        s->support[(size_t)a * n + s->supportCount[a]++] = b;
        s->support[(size_t)b * n + s->supportCount[b]++] = a;
    }
    return integral;
}

// x is a set of whole edges, in one piece and with degree 2: a tour
static void recordTour(Search* s) {
    unsigned int n = s->n, previous = LP_NONE, city = 0;
    unsigned int* path = s->stack;
    double cost = 0.0;
    for (unsigned int i = 0; i < n; i++) {
        path[i] = city;
        const unsigned int* neighbours = s->support + (size_t)city * n;
        unsigned int next = neighbours[0] == previous ? neighbours[1] : neighbours[0];
        cost += DIST_AT(s->D, n, city, next);
        previous = city;
        city = next;
    }
    if (cost >= s->best) return;
    s->best = cost;
    memcpy(s->bestPath, path, n * sizeof(unsigned int));
    TraceEmit(s->bestPath, n, n, cost); // frame: new incumbent
}

// Fixes, for good, the edges that by their reduced cost no better tour can treat otherwise. Only valid where no branching has been done.
static void fixByReducedCost(Search* s, double bound) {
    LP* lp = s->lp;
    for (unsigned int j = 0; j < lp->cols; j++) {
        if (lp->owner[j] != LP_NONE || lp->status[j] == BASIC || lp->lower[j] == lp->upper[j]) continue;
        if (!prunes(s, bound + fabs(lp->reduced[j]) - 1e-6)) continue;
        double x = lp->status[j] == AT_UPPER ? 1.0 : 0.0;
        LPSetBounds(lp, j, x, x);
    }
    LPDeleteFixedAtZero(lp);
}

// Solves the current linear program, cutting until that stops paying. Returns 0 when the node is finished: pruned, infeasible, or solved.
static int cut(Search* s, int isRoot, double* bound) {
    double previous = -DBL_MAX;
    unsigned int stalled = 0;
    while (!s->failed) {
        LPStatus status = LPSolve(s->lp, MAX_PIVOTS);
        if (status == LP_INFEASIBLE) return 0;
        *bound = LPBound(s->lp);
        if (prunes(s, *bound)) return 0;
        if (isRoot) fixByReducedCost(s, *bound);
        if (status == LP_PIVOT_LIMIT) return 1; // x means nothing, but the bound holds
        LPDropLooseConstraints(s->lp, MAX_AGE);

        int integral = readSolution(s);
        s->added = 0;
        cutSubtours(s);
        if (integral && !s->added && !s->failed) { recordTour(s); return 0; }
        unsigned int subtours = s->added;
        if (!integral && s->added < MAX_CUTS_PER_ROUND / 2) cutBlossomsAndCombs(s);
        if (!s->added) return 1;

        stalled = *bound - previous < STALL_PROGRESS * (s->best - *bound) ? stalled + 1 : 0;
        if (stalled >= STALL_ROUNDS && !subtours) return 1;
        previous = *bound;
    }
    return 0;
}

// The fractional edge that promises the most: for the likeliest ones, take a few pivots into each of the two cases, and see how far the bound rises.
static void chooseEdge(Search* s, double bound, unsigned int* a, unsigned int* b) {
    unsigned int candidate[PROBES][2], count = 0;
    double score[PROBES];
    unsigned int n = s->n;
    LP* lp = s->lp;
    for (unsigned int j = 0; j < lp->cols; j++) {
        if (lp->owner[j] != LP_NONE || lp->lower[j] == lp->upper[j]) continue;
        double x = LPValue(lp, j), fraction = fmin(x, 1.0 - x);
        // long edges say more about the rest of the tour
        double promise = fraction * (0.3 + lp->cost[j] / (1.0 + s->best / n)) + 1e-12;
        unsigned int at = count < PROBES ? count++ : PROBES;
        while (at > 0 && score[at - 1] < promise) {
            if (at < PROBES) { score[at] = score[at - 1]; candidate[at][0] = candidate[at - 1][0]; candidate[at][1] = candidate[at - 1][1]; }
            at--;
        }
        if (at < PROBES) { score[at] = promise; candidate[at][0] = lp->edges[j][0]; candidate[at][1] = lp->edges[j][1]; }
    }
    *a = *b = LP_NONE;
    double bestScore = -1.0;
    for (unsigned int k = 0; k < count; k++) {
        double rise[2];
        for (int x = 0; x < 2; x++) {
            unsigned int j = lp->edgeColumn[(size_t)candidate[k][0] * n + candidate[k][1]];
            LPSetBounds(lp, j, x, x);
            rise[x] = LPSolve(lp, PROBE_PIVOTS) == LP_INFEASIBLE ? s->best - bound : fmax(0.0, fmin(LPBound(lp), s->best) - bound);
            LPSetBounds(lp, j, 0.0, 1.0);
        }
        double value = fmin(rise[0], rise[1]) + 0.1 * fmax(rise[0], rise[1]);
        if (value > bestScore) { bestScore = value; *a = candidate[k][0]; *b = candidate[k][1]; }
    }
}

static void explore(Search* s, int isRoot) {
    double bound = -DBL_MAX;
    if (!cut(s, isRoot, &bound) || s->failed) return;
    unsigned int a, b;
    chooseEdge(s, bound, &a, &b);
    if (a == LP_NONE) { s->failed = 1; return; } // nothing left to branch on, and yet no answer: the linear program could not be solved
    for (int x = 1; x >= 0 && !s->failed; x--) {
        // (look the column up each time: they move)
        LPSetBounds(s->lp, s->lp->edgeColumn[(size_t)a * s->n + b], x, x);
        explore(s, 0);
        LPSetBounds(s->lp, s->lp->edgeColumn[(size_t)a * s->n + b], 0.0, 1.0);
    }
}

// ----------------------------------------------------------------

Tour* BranchAndCut_FindTour(const Graph* g) {
    unsigned int n = GraphGetNumVertices(g);
    if (n < 2) return NULL;
    if (n < 6) return BranchAndBoundOneTree_FindTour(g); // too small for blossoms, and trivial anyway

    size_t nn = (size_t)n * n;
    double* D = DistanceMatrixBuild(g);
    Search s = { .n = n, .words = (n + 63) / 64, .D = D, .best = DBL_MAX, .minImprovement = 1.0 };
    unsigned char* useful = malloc(nn);
    unsigned int (*edges)[2] = malloc(nn / 2 * sizeof(unsigned int[2]));
    double* costs = malloc(nn / 2 * sizeof(double));
    s.bestPath = malloc(n * sizeof(unsigned int));
    s.x = malloc(nn * sizeof(double)); s.w = malloc(nn * sizeof(double)); s.key = malloc(n * sizeof(double));
    s.support = malloc(nn * sizeof(unsigned int)); s.supportCount = malloc(n * sizeof(unsigned int));
    s.stack = malloc(n * sizeof(unsigned int)); s.label = malloc(n * sizeof(unsigned int)); s.member = malloc(n * sizeof(unsigned int));
    s.next = malloc(n * sizeof(unsigned int)); s.last = malloc(n * sizeof(unsigned int));
    s.sets = malloc(((size_t)n + 1) * s.words * sizeof(uint64_t));
    Tour* tour = NULL;
    if (!D || !useful || !edges || !costs || !s.bestPath || !s.x || !s.w || !s.key || !s.support || !s.supportCount || !s.stack || !s.label
        || !s.member || !s.next || !s.last || !s.sets) { s.failed = 1; goto done; }

    for (size_t i = 0; i < nn; i++) if (D[i] != DBL_MAX && D[i] != floor(D[i])) s.minImprovement = 0.0;
    Tour* start = IteratedLocalSearch_FindTour(g);
    if (start) {
        s.best = start->cost;
        memcpy(s.bestPath, start->path, n * sizeof(unsigned int));
        TourDestroy(&start);
    } else { // too sparse for ILS to find a tour, perhaps because there is none. The 1-tree method needs no incumbent
        free(D); D = NULL;
        tour = BranchAndBoundOneTree_FindTour(g);
        goto done;
    }

    int open = OneTree_UsefulEdges(g, s.best, useful);
    if (open < 0) s.failed = 1;
    if (open > 0) {
        unsigned int count = 0;
        for (unsigned int a = 0; a < n; a++)
            for (unsigned int b = a + 1; b < n; b++)
                if (useful[(size_t)a * n + b]) { edges[count][0] = a; edges[count][1] = b; costs[count++] = DIST_AT(D, n, a, b); }
        s.lp = LPCreate(n, count, edges, costs);
        s.failed = s.lp == NULL;
        for (unsigned int v = 0; v < n && !s.failed; v++) {
            clear(&s, s.sets);
            put(s.sets, v);
            s.failed = !LPAddConstraint(s.lp, s.sets, 1, 2.0, 1);
        }
        if (!s.failed) explore(&s, 1);
    }

    if (!s.failed && (tour = TourCreate(n)) != NULL) {
        memcpy(tour->path, s.bestPath, n * sizeof(unsigned int));
        tour->path[n] = tour->path[0];
        tour->cost = s.best;
    }
done:
    if (s.failed) fprintf(stderr, "Error: Branch & Cut ran out of memory, or into numerical trouble.\n"); // the incumbent is not proven optimal
    LPDestroy(&s.lp);
    free(D); free(useful); free(edges); free(costs); free(s.bestPath); free(s.x); free(s.w); free(s.key); free(s.support); free(s.supportCount);
    free(s.stack); free(s.label); free(s.member); free(s.next); free(s.last); free(s.sets);
    return tour;
}
