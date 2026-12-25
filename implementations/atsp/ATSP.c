// ATSP.c - Iterated Local Search for the asymmetric TSP, with moves that never reverse a stretch of the tour.
//
// O(N * ATSP_NEIGHBOURS) per city examined.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// The only way to reconnect three edges without reversing anything is to exchange two adjacent stretches:
//     a [b ... p] [c ... e] f   ->   a [c ... e] [b ... p] f
// That is the local search move here.
// It includes moving a single city, or any chain of cities.
// The kick is a double bridge: three consecutive stretches B C D become D C B.
// It exchanges four edges, so one move of the local search cannot undo it.

// Resources used:
// Kanellakis & Papadimitriou, "Local Search for the Asymmetric Traveling Salesman Problem" (1980).
// Martin, Otto & Felten, "Large-Step Markov Chains for the Traveling Salesman Problem" (1991).

#include "../../headers/ATSP.h"
#include "../../headers/DistanceMatrix.h"
#include "../../headers/NeighbourList.h"
#include "../../headers/Metaheuristics.h"
#include "../../headers/Timer.h"
#include "../../headers/Trace.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned int n;
    double* D;              // D[a][b]: from a to b; a large penalty where there is no arc
    double penalty;
    NeighbourList* nl;      // nearest successors
    unsigned int* tour;
    unsigned int* pos;
    unsigned int* scratch;
    unsigned int* queue;    // circular; cities whose outgoing arc may be improvable
    unsigned char* queued;
    unsigned int qHead, qCount;
} State;

static double dist(const State* s, unsigned int a, unsigned int b) { return DIST_AT(s->D, s->n, a, b); }
static unsigned int at(const State* s, unsigned int i) { return s->tour[i % s->n]; }

static void push(State* s, unsigned int c) {
    if (s->queued[c]) return;
    s->queued[c] = 1;
    s->queue[(s->qHead + s->qCount++) % s->n] = c;
}

// rearranges the stretches starting at position `first`, of the given lengths, into reverse order (each keeps its direction)
static void rearrange(State* s, unsigned int first, const unsigned int* lengths, unsigned int count) {
    unsigned int total = 0, out = 0;
    for (unsigned int k = 0; k < count; k++) total += lengths[k];
    unsigned int end = total;
    for (unsigned int k = count; k-- > 0;) {
        for (unsigned int i = end - lengths[k]; i < end; i++) s->scratch[out++] = at(s, first + i);
        end -= lengths[k];
    }
    for (unsigned int i = 0; i < total; i++) {
        unsigned int p = (first + i) % s->n;
        s->tour[p] = s->scratch[i];
        s->pos[s->tour[p]] = p;
    }
}

// applies the best move that gives city a one of its candidate successors; returns the gain (0 if none improves)
static double improve(State* s, unsigned int a) {
    unsigned int n = s->n, start = s->pos[a] + 1, b = at(s, start);
    double best = LS_EPS;
    unsigned int bestFirst = 0, bestSecond = 0; // lengths of [b..p] and [c..e]

    for (unsigned int i = 0; i < NeighbourListCount(s->nl, a); i++) {
        unsigned int c = NeighbourListGet(s->nl, a, i);
        if (dist(s, a, c) >= dist(s, a, b)) break; // sorted: some removed arc must be longer than the one added after it, and that is this one
        unsigned int first = (s->pos[c] + n - start % n) % n;
        unsigned int p = at(s, start + first - 1);
        double open = dist(s, a, b) + dist(s, p, c) - dist(s, a, c);
        // e runs from c to the city before a (n - 1 - first cities)
        for (unsigned int second = 1; second < n - first; second++) {
            unsigned int e = at(s, start + first + second - 1), f = at(s, start + first + second);
            double gain = open + dist(s, e, f) - dist(s, e, b) - dist(s, p, f);
            if (gain > best) { best = gain; bestFirst = first; bestSecond = second; }
        }
    }
    if (bestFirst == 0) return 0.0;

    unsigned int p = at(s, start + bestFirst - 1), e = at(s, start + bestFirst + bestSecond - 1);
    rearrange(s, start, (unsigned int[]){ bestFirst, bestSecond }, 2);
    push(s, a); push(s, p); push(s, e);
    return best;
}

static double descend(State* s) {
    double total = 0.0;
    while (s->qCount > 0) {
        unsigned int c = s->queue[s->qHead];
        s->qHead = (s->qHead + 1) % s->n;
        s->qCount--;
        s->queued[c] = 0;
        total += improve(s, c);
    }
    return total;
}

static double tourCost(const State* s) {
    double cost = 0.0;
    for (unsigned int i = 0; i < s->n; i++) cost += dist(s, s->tour[i], at(s, i + 1));
    return cost;
}

static void kick(State* s) {
    unsigned int n = s->n, longest = (n - 1) / 3 < ATSP_KICK_LENGTH ? (n - 1) / 3 : ATSP_KICK_LENGTH;
    unsigned int first = (unsigned int)rand() % n, lengths[3], next = first;
    push(s, at(s, first + n - 1));
    for (int k = 0; k < 3; k++) {
        lengths[k] = 1 + (unsigned int)rand() % longest;
        next += lengths[k];
        push(s, at(s, next - 1)); // the last city of each stretch gets a new successor
    }
    rearrange(s, first, lengths, 3);
}

Tour* ATSP_IteratedLocalSearch(const Graph* g, double seconds) {
    double start = TimerNow();
    unsigned int n = GraphGetNumVertices(g);
    if (n < 2) return NULL;
    if (n < 4) { // at most two tours, one per direction: some start of Nearest Neighbour finds the best
        Tour* best = NULL;
        for (unsigned int v = 0; v < n; v++) {
            Tour* t = NearestNeighbour_FindTour(g, v);
            if (t && (!best || t->cost < best->cost)) { TourDestroy(&best); best = t; }
            else TourDestroy(&t);
        }
        return best;
    }

    State s = { .n = n };
    s.D = DistanceMatrixBuild(g);
    s.nl = NeighbourListBuild(g, ATSP_NEIGHBOURS);
    s.tour = malloc(n * sizeof(unsigned int));
    s.pos = malloc(n * sizeof(unsigned int));
    s.scratch = malloc(n * sizeof(unsigned int));
    s.queue = malloc(n * sizeof(unsigned int));
    s.queued = calloc(n, 1);
    unsigned int* current = malloc(n * sizeof(unsigned int)); // the tour kicks start from; s.tour is the one being tried
    Tour* best = TourCreate(n);
    if (!current || !s.D || !s.nl || !s.tour || !s.pos || !s.scratch || !s.queue || !s.queued || !best) { TourDestroy(&best); goto done; }

    double maxWeight = 0.0;
    for (size_t i = 0; i < (size_t)n * n; i++) if (s.D[i] != DBL_MAX && s.D[i] > maxWeight) maxWeight = s.D[i];
    s.penalty = (maxWeight + 1.0) * n;
    for (size_t i = 0; i < (size_t)n * n; i++) if (s.D[i] == DBL_MAX) s.D[i] = s.penalty;

    // any start will do: the descent and the kicks soon erase it
    for (unsigned int i = 0; i < n; i++) { s.tour[i] = s.pos[i] = i; push(&s, i); }
    descend(&s);
    double cost = tourCost(&s);
    memcpy(best->path, s.tour, n * sizeof(unsigned int));
    memcpy(current, s.tour, n * sizeof(unsigned int));

    // Accepting only improvements gets stuck: without reversals, some better tours are several moves away, uphill first.
    // So slightly worse tours are accepted too, as in Simulated Annealing, and ever less so.
    double bestCost = cost, T = 0.0;
    const double edge = cost < s.penalty ? cost / n : 0.0;
    for (unsigned long it = 0;; it++) {
        if (it % 64 == 0) {
            double progress = seconds > 0.0 ? (TimerNow() - start) / seconds : (double)it / ((double)ATSP_MULTIPLIER * n);
            if (progress >= 1.0) break;
            T = ATSP_TEMPERATURE * edge * pow(0.01, progress);
        }
        kick(&s);
        descend(&s);
        double candidate = tourCost(&s);
        if (candidate <= cost + LS_EPS - T * log((rand() + 1.0) / (RAND_MAX + 1.0))) {
            cost = candidate;
            memcpy(current, s.tour, n * sizeof(unsigned int));
            if (cost < bestCost - LS_EPS) {
                bestCost = cost;
                memcpy(best->path, current, n * sizeof(unsigned int));
                TraceEmit(best->path, n, n, bestCost); // frame: new best
            }
        } else {
            memcpy(s.tour, current, n * sizeof(unsigned int));
            for (unsigned int i = 0; i < n; i++) s.pos[s.tour[i]] = i;
        }
    }

    best->path[n] = best->path[0];
    best->cost = bestCost;
    if (bestCost >= s.penalty) {
        fprintf(stderr, "Warning: no valid tour found (graph too sparse?).\n");
        TourDestroy(&best);
    }
done:
    free(current);
    free(s.D); NeighbourListDestroy(&s.nl);
    free(s.tour); free(s.pos); free(s.scratch); free(s.queue); free(s.queued);
    return best;
}