// LocalSearch.c - Lin-Kernighan + Or-Opt local search over an array tour, with kicks and rollback.
// See LocalSearch.h.
//
// Creating it is O(N^2 * log N).
// A move costs O(N) at worst (array reversals), usually far less.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// Three ideas make it fast:
//   - Candidate lists: only edges to near neighbours are worth adding.
//   - A work queue ("don't-look bits"): after a change, only the cities it touched need another look.
//   - A journal: every change to the tour is expressed as reversals of position ranges.
//     A reversal is its own inverse, so undoing is replaying the journal backwards; no tour copies are needed.
//
// The Lin-Kernighan step removes a tour edge (t1,t2) and adds (t2,t3), with t3 near t2. That forces out one edge (t3,t4) at t3, and adding (t4,t1) would close the tour: a 2-Opt move.
// If closing does not pay, the same step is repeated from t4 as the new t2, and so on: a chain of 2-Opt moves of which only the total has to be an improvement.
// The chain goes on only while the edges removed so far outweigh those added ("gain criterion"), and tries several alternatives at its first levels (LK_BREADTH).

// Resources used:
// Lin & Kernighan, "An Effective Heuristic Algorithm for the Traveling-Salesman Problem" (1973).
// Johnson & McGeoch, "The Traveling Salesman Problem: A Case Study in Local Optimization" (1997).

#include "../../TravelingSalesmanProblem.h"
#include "../../headers/LocalSearch.h"
#include "../../headers/DistanceMatrix.h"
#include "../../headers/Metaheuristics.h"

#include <stdlib.h>
#include <string.h>

static double dist(const LocalSearch* s, unsigned int a, unsigned int b) { return DIST_AT(s->D, s->n, a, b); }
static unsigned int succ(const LocalSearch* s, unsigned int c) { unsigned int i = s->pos[c] + 1; return s->tour[i == s->n ? 0 : i]; }
static unsigned int pred(const LocalSearch* s, unsigned int c) { unsigned int i = s->pos[c]; return s->tour[(i == 0 ? s->n : i) - 1]; }

static void push(LocalSearch* s, unsigned int c) {
    if (s->queued[c]) return;
    s->queued[c] = 1;
    s->queue[(s->qHead + s->qCount++) % s->n] = c;
}

// reverses the cyclic position range from..to (inclusive; may wrap past the end of the array)
static void reverseRange(LocalSearch* s, unsigned int from, unsigned int to) {
    unsigned int n = s->n;
    unsigned int swaps = ((to + n - from) % n + 1) / 2;
    while (swaps-- > 0) {
        unsigned int a = s->tour[from], b = s->tour[to];
        s->tour[from] = b; s->pos[b] = from;
        s->tour[to] = a;   s->pos[a] = to;
        from = (from + 1 == n) ? 0 : from + 1;
        to = (to == 0) ? n - 1 : to - 1;
    }
}

// reverseRange + journal entry
static void apply(LocalSearch* s, unsigned int from, unsigned int to) {
    if (s->jCount == s->jCapacity) {
        size_t capacity = s->jCapacity * 2;
        Range* grown = realloc(s->journal, capacity * sizeof(Range));
        if (!grown) { s->outOfMemory = 1; return; }
        s->journal = grown;
        s->jCapacity = capacity;
    }
    s->journal[s->jCount++] = (Range){ from, to };
    reverseRange(s, from, to);
}

// exchanges the adjacent blocks at positions start..start+lenA-1 and start+lenA..start+lenA+lenB-1, optionally flipping one of them.
static void swapBlocks(LocalSearch* s, unsigned int start, unsigned int lenA, unsigned int lenB, int flipA, int flipB) {
    unsigned int n = s->n;
    apply(s, start, (start + lenA + lenB - 1) % n);                                        // A B -> B' A'
    if (!flipB) apply(s, start, (start + lenB - 1) % n);                                   // B' -> B
    if (!flipA) apply(s, (start + lenB) % n, (start + lenB + lenA - 1) % n);               // A' -> A
}

// undoes the journal's latest entries, down to `count` of them
static void undoTo(LocalSearch* s, size_t count) {
    while (s->jCount > count) { s->jCount--; reverseRange(s, s->journal[s->jCount].from, s->journal[s->jCount].to); }
}

// 2-Opt move: with t2 next to t1 and t4 next to t3 on the same side, replaces edges (t1,t2), (t3,t4) by (t2,t3), (t4,t1).
// forward: t2 follows t1 (and t3 follows t4). Reverses the stretch between the edges, or its complement if that is shorter.
static void moveTwoOpt(LocalSearch* s, unsigned int t2, unsigned int t4, int forward) {
    unsigned int from = s->pos[forward ? t2 : t4], to = s->pos[forward ? t4 : t2];
    unsigned int len = (to + s->n - from) % s->n + 1;
    if (len <= s->n / 2) { apply(s, from, to); return; }
    apply(s, (to + 1) % s->n, (from + s->n - 1) % s->n);
}

static const unsigned int LK_BREADTH[LK_MAX_DEPTH] = LK_BREADTHS;

// One level of the chain: (t1,t2) is a tour edge, and `open` is the gain so far counting (t1,t2) as removed.
// Returns the gain of the improving chain it applied, or 0 with the tour unchanged.
static double lkStep(LocalSearch* s, unsigned int t1, unsigned int t2, double open, unsigned int depth) {
    unsigned int breadth = LK_BREADTH[depth], found = 0;
    struct { unsigned int t3, t4; double open; } best[LK_MAX_BREADTH]; // most promising first

    // which side of t1 t2 is on may have flipped, as moveTwoOpt may reverse the complement
    int forward = succ(s, t1) == t2;
    unsigned int count = NeighbourListCount(s->nl, t2);
    for (unsigned int i = 0; i < count; i++) {
        unsigned int t3 = NeighbourListGet(s->nl, t2, i);
        double g = open - dist(s, t2, t3);
        if (g <= LS_EPS) break; // sorted nearest-first
        unsigned int t4 = forward ? pred(s, t3) : succ(s, t3);
        if (t3 == t1 || t4 == t2) continue; // already tour neighbours of t2

        double next = g + dist(s, t3, t4);
        double gain = next - dist(s, t4, t1);
        if (gain > LS_EPS) {
            moveTwoOpt(s, t2, t4, forward);
            push(s, t1); push(s, t2); push(s, t3); push(s, t4);
            return gain;
        }
        unsigned int at = found < breadth ? found++ : breadth;
        while (at > 0 && best[at - 1].open < next) { if (at < breadth) best[at] = best[at - 1]; at--; }
        if (at < breadth) { best[at].t3 = t3; best[at].t4 = t4; best[at].open = next; }
    }
    if (depth + 1 == LK_MAX_DEPTH) return 0.0;

    for (unsigned int i = 0; i < found && !s->outOfMemory; i++) {
        size_t mark = s->jCount;
        moveTwoOpt(s, t2, best[i].t4, succ(s, t1) == t2);
        double gain = lkStep(s, t1, best[i].t4, best[i].open, depth + 1);
        if (gain > 0.0) { push(s, t2); push(s, best[i].t3); push(s, best[i].t4); return gain; }
        undoTo(s, mark);
    }
    return 0.0;
}

// Tries to find an improving chain that gives city c a new edge. Returns the gain (0 if none).
static double tryLinKernighan(LocalSearch* s, unsigned int c) {
    unsigned int before = pred(s, c), after = succ(s, c);
    double gain = lkStep(s, before, c, dist(s, before, c), 0);
    return gain > 0.0 ? gain : lkStep(s, after, c, dist(s, after, c), 0);
}

// Tries to move a chain of 1..3 cities that starts (or ends) at city a next to one of a's near neighbours. Returns the gain (0 if none).
static double tryOrOpt(LocalSearch* s, unsigned int a) {
    unsigned int n = s->n;
    for (int forward = 0; forward < 2; forward++) {
        unsigned int e = a; // the other end of the chain a..e, which extends forwards or backwards from a
        for (unsigned int len = 1; len <= 3 && len + 3 <= n; len++) {
            if (len > 1) e = forward ? succ(s, e) : pred(s, e);
            unsigned int p = forward ? pred(s, a) : succ(s, a);
            unsigned int q = forward ? succ(s, e) : pred(s, e);
            double removed = dist(s, p, a) + dist(s, e, q) - dist(s, p, q);
            if (removed <= LS_EPS) continue;

            unsigned int first = s->pos[forward ? a : e]; // the chain occupies positions first..first+len-1
            unsigned int count = NeighbourListCount(s->nl, a);
            for (unsigned int t = 0; t < count; t++) {
                unsigned int c = NeighbourListGet(s->nl, a, t);
                double g = removed - dist(s, a, c);
                if (g <= LS_EPS) break;
                if ((s->pos[c] + n - first) % n < len) continue; // c is in the chain

                for (int after = 0; after < 2; after++) {
                    unsigned int f = after ? succ(s, c) : pred(s, c); // insert between c and f, with a next to c
                    if ((s->pos[f] + n - first) % n < len) continue;
                    double gain = g + dist(s, c, f) - dist(s, e, f);
                    if (gain <= LS_EPS) continue;

                    // cities between the chain and the insertion edge, going up and going down; move across the shorter side
                    unsigned int left = s->pos[after ? c : f], right = s->pos[after ? f : c];
                    unsigned int up = (left + n - (first + len - 1) % n) % n;
                    unsigned int down = (first + n - right) % n;
                    int flip = (after != 0) != (forward != 0); // does the chain change direction?
                    if (up <= down) swapBlocks(s, first, len, up, flip, 0);
                    else swapBlocks(s, right, down, len, 0, flip);
                    push(s, p); push(s, q); push(s, a); push(s, e); push(s, c); push(s, f);
                    return gain;
                }
            }
        }
    }
    return 0.0;
}

double LocalSearchDescend(LocalSearch* s) {
    double total = 0.0;
    while (s->qCount > 0 && !s->outOfMemory) {
        unsigned int c = s->queue[s->qHead];
        s->qHead = (s->qHead + 1) % s->n;
        s->qCount--;
        s->queued[c] = 0;

        double gain = tryLinKernighan(s, c);
        if (gain == 0.0) gain = tryOrOpt(s, c);
        if (gain > 0.0) { total += gain; push(s, c); }
    }
    return total;
}

double LocalSearchKick(LocalSearch* s) {
    unsigned int n = s->n;
    unsigned int maxLen = (n - 2) / 2 < ILS_KICK_LENGTH ? (n - 2) / 2 : ILS_KICK_LENGTH;
    unsigned int start = (unsigned int)rand() % n;
    unsigned int lenA = 1 + (unsigned int)rand() % maxLen, lenB = 1 + (unsigned int)rand() % maxLen;

    unsigned int before = s->tour[(start + n - 1) % n], after = s->tour[(start + lenA + lenB) % n];
    unsigned int a1 = s->tour[start], a2 = s->tour[(start + lenA - 1) % n];
    unsigned int b1 = s->tour[(start + lenA) % n], b2 = s->tour[(start + lenA + lenB - 1) % n];

    swapBlocks(s, start, lenA, lenB, 0, 0);
    push(s, before); push(s, a1); push(s, a2); push(s, b1); push(s, b2); push(s, after);
    return dist(s, before, b1) + dist(s, b2, a1) + dist(s, a2, after)
         - dist(s, before, a1) - dist(s, a2, b1) - dist(s, b2, after);
}

void LocalSearchCheckpoint(LocalSearch* s) { s->jCount = 0; }

void LocalSearchRollback(LocalSearch* s) { undoTo(s, 0); }

double LocalSearchSetTour(LocalSearch* s, const unsigned int* path) {
    double cost = 0.0;
    memcpy(s->tour, path, s->n * sizeof(unsigned int));
    memset(s->queued, 0, s->n);
    s->qHead = s->qCount = 0;
    s->jCount = 0;
    for (unsigned int i = 0; i < s->n; i++) {
        s->pos[s->tour[i]] = i;
        push(s, s->tour[i]);
        cost += dist(s, s->tour[i], s->tour[i + 1 == s->n ? 0 : i + 1]);
    }
    return cost;
}

double LocalSearchCost(const LocalSearch* s) {
    double cost = 0.0;
    for (unsigned int i = 0; i < s->n; i++) cost += dist(s, s->tour[i], s->tour[i + 1 == s->n ? 0 : i + 1]);
    return cost < s->penalty ? cost : DBL_MAX;
}

LocalSearch* LocalSearchCreate(const Graph* g) {
    unsigned int n = GraphGetNumVertices(g);
    if (n < 4) return NULL;
    LocalSearch* s = calloc(1, sizeof(LocalSearch));
    if (!s) return NULL;

    s->n = n;
    s->jCapacity = 256;
    s->D = DistanceMatrixBuild(g);
    s->nl = NeighbourListBuild(g, LS_LIST_SIZE);
    s->tour = malloc(n * sizeof(unsigned int));
    s->pos = malloc(n * sizeof(unsigned int));
    s->queue = malloc(n * sizeof(unsigned int));
    s->queued = calloc(n, 1);
    s->journal = malloc(s->jCapacity * sizeof(Range));
    if (!s->D || !s->nl || !s->tour || !s->pos || !s->queue || !s->queued || !s->journal) { LocalSearchDestroy(&s); return NULL; }

    double maxWeight = 0.0;
    for (size_t i = 0; i < (size_t)n * n; i++) if (s->D[i] != DBL_MAX && s->D[i] > maxWeight) maxWeight = s->D[i];
    s->penalty = (maxWeight + 1.0) * n;
    for (size_t i = 0; i < (size_t)n * n; i++) if (s->D[i] == DBL_MAX) s->D[i] = s->penalty;
    return s;
}

void LocalSearchDestroy(LocalSearch** p) {
    if (!p || !*p) return;
    LocalSearch* s = *p;
    free(s->D); NeighbourListDestroy(&s->nl);
    free(s->tour); free(s->pos); free(s->queue); free(s->queued); free(s->journal);
    free(s);
    *p = NULL;
}
