// IteratedLocalSearch.c - Iterated Local Search (ILS) for TSP: 2-Opt + Or-Opt descent, kicked by a double bridge.
//
// O(ILS_MULTIPLIER * N) kicks; each one costs O(N) at worst (array reversals), usually far less.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// GRASP restarts from scratch every time and so throws away everything it learned. ILS instead keeps ONE good tour and repeats:
//   1. Kick: swap two short neighbouring stretches of the tour (a "double bridge" -- the classic move that 2-Opt cannot easily undo).
//   2. Descend: 2-Opt + Or-Opt, but only around the cities the kick touched (a work queue, i.e. "don't-look bits").
//   3. Keep the result if it is not worse, otherwise roll back.
// Because the kick is local, step 2 looks at a handful of cities instead of all N, so tens of thousands of kicks fit in a second.
//
// Every change to the tour -- 2-Opt move, Or-Opt move or kick -- is expressed as reversals of position ranges.
// A reversal is its own inverse, so rolling back is just replaying the journal of reversals backwards; no tour copies are needed.

// Resources used:
// Lourenço, Martin & Stützle, "Iterated Local Search" (2003).
// Johnson & McGeoch, "The Traveling Salesman Problem: A Case Study in Local Optimization" (1997).

#include "../../TravelingSalesmanProblem.h"
#include "../../headers/NeighbourList.h"
#include "../../headers/DistanceMatrix.h"
#include "../../headers/Metaheuristics.h"
#include "../../headers/Trace.h"

#include <stdio.h>
#include <stdlib.h>

typedef struct { unsigned int from, to; } Range;

typedef struct {
    unsigned int n;
    double* D;                  // missing edges hold a large finite penalty, so the arithmetic below stays valid
    NeighbourList* nl;
    unsigned int* tour;
    unsigned int* pos;          // pos[tour[i]] == i
    unsigned int* queue;        // circular work queue of cities whose surroundings changed
    unsigned char* queued;
    unsigned int qHead, qCount;
    Range* journal;             // reversals since the last kick
    size_t jCount, jCapacity;
    int outOfMemory;
} ILS;

static double dist(const ILS* s, unsigned int a, unsigned int b) { return DIST_AT(s->D, s->n, a, b); }
static unsigned int succ(const ILS* s, unsigned int c) { unsigned int i = s->pos[c] + 1; return s->tour[i == s->n ? 0 : i]; }
static unsigned int pred(const ILS* s, unsigned int c) { unsigned int i = s->pos[c]; return s->tour[(i == 0 ? s->n : i) - 1]; }

static void push(ILS* s, unsigned int c) {
    if (s->queued[c]) return;
    s->queued[c] = 1;
    s->queue[(s->qHead + s->qCount++) % s->n] = c;
}

// reverses the cyclic position range from..to (inclusive; may wrap past the end of the array)
static void reverseRange(ILS* s, unsigned int from, unsigned int to) {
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
static void apply(ILS* s, unsigned int from, unsigned int to) {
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
static void swapBlocks(ILS* s, unsigned int start, unsigned int lenA, unsigned int lenB, int flipA, int flipB) {
    unsigned int n = s->n;
    apply(s, start, (start + lenA + lenB - 1) % n);                                        // A B -> B' A'
    if (!flipB) apply(s, start, (start + lenB - 1) % n);                                   // B' -> B
    if (!flipA) apply(s, (start + lenB) % n, (start + lenB + lenA - 1) % n);               // A' -> A
}

// Tries one improving 2-Opt move that gives city a a shorter tour edge. Returns the gain (0 if none).
static double tryTwoOpt(ILS* s, unsigned int a) {
    for (int forward = 0; forward < 2; forward++) {
        unsigned int b = forward ? succ(s, a) : pred(s, a);
        double dAB = dist(s, a, b);
        unsigned int count = NeighbourListCount(s->nl, a);
        for (unsigned int t = 0; t < count; t++) {
            unsigned int c = NeighbourListGet(s->nl, a, t);
            double g = dAB - dist(s, a, c);
            if (g <= ILS_EPS) break; // sorted nearest-first
            unsigned int d = forward ? succ(s, c) : pred(s, c);
            double gain = g + dist(s, c, d) - dist(s, b, d);
            if (gain <= ILS_EPS) continue;

            // (a,b) and (c,d) become (a,c) and (b,d): reverse the stretch between them, or its complement if that is shorter
            unsigned int from = s->pos[forward ? b : a], to = s->pos[forward ? c : d];
            unsigned int len = (to + s->n - from) % s->n + 1;
            if (len <= s->n / 2) apply(s, from, to);
            else apply(s, (to + 1) % s->n, (from + s->n - 1) % s->n);
            push(s, a); push(s, b); push(s, c); push(s, d);
            return gain;
        }
    }
    return 0.0;
}

// Tries to move a chain of 1..3 cities that starts (or ends) at city a next to one of a's near neighbours. Returns the gain (0 if none).
static double tryOrOpt(ILS* s, unsigned int a) {
    unsigned int n = s->n;
    for (int forward = 0; forward < 2; forward++) {
        unsigned int e = a; // the other end of the chain a..e, which extends forwards or backwards from a
        for (unsigned int len = 1; len <= 3 && len + 3 <= n; len++) {
            if (len > 1) e = forward ? succ(s, e) : pred(s, e);
            unsigned int p = forward ? pred(s, a) : succ(s, a);
            unsigned int q = forward ? succ(s, e) : pred(s, e);
            double removed = dist(s, p, a) + dist(s, e, q) - dist(s, p, q);
            if (removed <= ILS_EPS) continue;

            unsigned int first = s->pos[forward ? a : e]; // the chain occupies positions first..first+len-1
            unsigned int count = NeighbourListCount(s->nl, a);
            for (unsigned int t = 0; t < count; t++) {
                unsigned int c = NeighbourListGet(s->nl, a, t);
                double g = removed - dist(s, a, c);
                if (g <= ILS_EPS) break;
                if ((s->pos[c] + n - first) % n < len) continue; // c is in the chain

                for (int after = 0; after < 2; after++) {
                    unsigned int f = after ? succ(s, c) : pred(s, c); // insert between c and f, with a next to c
                    if ((s->pos[f] + n - first) % n < len) continue;
                    double gain = g + dist(s, c, f) - dist(s, e, f);
                    if (gain <= ILS_EPS) continue;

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

// local search until the work queue is empty; returns the total gain
static double descend(ILS* s) {
    double total = 0.0;
    while (s->qCount > 0 && !s->outOfMemory) {
        unsigned int c = s->queue[s->qHead];
        s->qHead = (s->qHead + 1) % s->n;
        s->qCount--;
        s->queued[c] = 0;

        double gain = tryTwoOpt(s, c);
        if (gain == 0.0) gain = tryOrOpt(s, c);
        if (gain > 0.0) { total += gain; push(s, c); }
    }
    return total;
}

// localized double bridge: exchanges two short adjacent stretches. Returns the change in cost.
static double kick(ILS* s) {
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

static void rollback(ILS* s) {
    while (s->jCount > 0) { s->jCount--; reverseRange(s, s->journal[s->jCount].from, s->journal[s->jCount].to); }
}

// nearest-neighbour start on the penalised matrix (so it also works on sparse graphs)
static double buildStart(ILS* s) {
    unsigned int n = s->n;
    double cost = 0.0;
    for (unsigned int i = 0; i < n; i++) s->tour[i] = i;
    for (unsigned int i = 1; i < n; i++) {
        unsigned int best = i;
        for (unsigned int j = i + 1; j < n; j++)
            if (dist(s, s->tour[i - 1], s->tour[j]) < dist(s, s->tour[i - 1], s->tour[best])) best = j;
        unsigned int c = s->tour[best]; s->tour[best] = s->tour[i]; s->tour[i] = c;
        cost += dist(s, s->tour[i - 1], c);
    }
    for (unsigned int i = 0; i < n; i++) s->pos[s->tour[i]] = i;
    return cost + dist(s, s->tour[n - 1], s->tour[0]);
}

Tour* IteratedLocalSearch_FindTour(const Graph* g) {
    unsigned int n = GraphGetNumVertices(g);
    if (n < 2) return NULL;
    if (n < 4) return NearestNeighbour_FindTour(g, 0); // at most one distinct tour

    ILS s = { .n = n, .jCapacity = 256 };
    s.D = DistanceMatrixBuild(g);
    s.nl = NeighbourListBuild(g, ILS_NEIGHBOURS);
    s.tour = malloc(n * sizeof(unsigned int));
    s.pos = malloc(n * sizeof(unsigned int));
    s.queue = malloc(n * sizeof(unsigned int));
    s.queued = calloc(n, 1);
    s.journal = malloc(s.jCapacity * sizeof(Range));

    Tour* result = NULL;
    if (s.D && s.nl && s.tour && s.pos && s.queue && s.queued && s.journal) {
        // a missing edge costs more than any tour made of real edges
        double maxWeight = 0.0;
        for (size_t i = 0; i < (size_t)n * n; i++) if (s.D[i] != DBL_MAX && s.D[i] > maxWeight) maxWeight = s.D[i];
        double penalty = (maxWeight + 1.0) * n;
        for (size_t i = 0; i < (size_t)n * n; i++) if (s.D[i] == DBL_MAX) s.D[i] = penalty;

        double cost = buildStart(&s);
        for (unsigned int i = 0; i < n; i++) push(&s, s.tour[i]);
        cost -= descend(&s);
        TraceEmit(s.tour, n, n, cost); // frame: first local optimum

        for (unsigned long it = 0; it < (unsigned long)ILS_MULTIPLIER * n && !s.outOfMemory; it++) {
            s.jCount = 0;
            double delta = kick(&s);
            delta -= descend(&s);
            if (delta > ILS_EPS) { rollback(&s); continue; }
            cost += delta;
            if (delta < -ILS_EPS) TraceEmit(s.tour, n, n, cost); // frame: new best
        }

        // recompute from the graph's own edges: drops accumulated rounding, and catches penalised (missing) ones
        double exact = 0.0;
        for (unsigned int i = 0; i < n; i++) exact += dist(&s, s.tour[i], s.tour[(i + 1) % n]);
        if (s.outOfMemory) fprintf(stderr, "Error: ILS ran out of memory.\n");
        else if (exact >= penalty) fprintf(stderr, "Warning: ILS found no valid tour (graph too sparse?).\n");
        else if ((result = TourCreate(n)) != NULL) {
            for (unsigned int i = 0; i < n; i++) result->path[i] = s.tour[i];
            result->path[n] = result->path[0];
            result->cost = exact;
        }
    }

    free(s.D); NeighbourListDestroy(&s.nl);
    free(s.tour); free(s.pos); free(s.queue); free(s.queued); free(s.journal);
    return result;
}