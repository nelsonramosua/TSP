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
// The Lin-Kernighan step removes a tour edge (t1,t2) and adds (t2,t3), with t3 near t2.
// Then one of t3's two edges has to go, (t3,t4), and adding (t4,t1) might close the tour.
// If that is not an improvement, or gives several cycles instead of a tour, the same step is repeated from t4, up to LK_MAX_DEPTH times: moves exchange up to five edges, as in Helsgaun's LKH.
// The tour itself is not touched until an improving move is found; whether a set of exchanges gives a tour is worked out from the positions of the edges' ends (reconnect()).
// The search goes on only while the edges removed so far outweigh those added ("gain criterion"), and tries only a few alternatives at each level (LK_BREADTHS).

// Resources used:
// Lin & Kernighan, "An Effective Heuristic Algorithm for the Traveling-Salesman Problem" (1973).
// Helsgaun, "An Effective Implementation of the Lin-Kernighan Traveling Salesman Heuristic" (2000).
// Johnson & McGeoch, "The Traveling Salesman Problem: A Case Study in Local Optimization" (1997).

#include "../../TravelingSalesmanProblem.h"
#include "../../headers/LocalSearch.h"
#include "../../headers/DistanceMatrix.h"
#include "../../headers/Metaheuristics.h"
#include "../../headers/Trace.h"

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

// ---- Lin-Kernighan step

static const unsigned int LK_BREADTH[LK_MAX_DEPTH] = LK_BREADTHS;

// The k edges (t[0],t[1]), (t[2],t[3]), ... leave the tour, which falls apart into k segments, and (t[1],t[2]), (t[3],t[4]), ..., (t[2k-1],t[0]) are to join them again.
// Do they give one cycle, or several? If one, and `perform` is set, makes the move. Returns whether it is one. O(k^2), plus the reversals.
static int reconnect(LocalSearch* s, const unsigned int* t, unsigned int k, int perform) {
    unsigned int n = s->n;
    unsigned int cut[LK_MAX_DEPTH + 1] = { 0 }; // cut[j]: position where segment j starts, right after a removed edge; ascending
    unsigned int startOf[LK_MAX_DEPTH + 1] = { 0 };
    for (unsigned int e = 0; e < k; e++) {
        unsigned int a = s->pos[t[2 * e]], b = s->pos[t[2 * e + 1]];
        startOf[e] = (a + 1 == b || (a == n - 1 && b == 0)) ? b : a;
        unsigned int at = e;
        while (at > 0 && cut[at - 1] > startOf[e]) { cut[at] = cut[at - 1]; at--; }
        cut[at] = startOf[e];
    }

    // each t is an end of a segment: 2j = the first city of segment j, 2j + 1 = its last
    unsigned int end[2 * LK_MAX_DEPTH + 2], partner[2 * LK_MAX_DEPTH + 2] = { 0 };
    for (unsigned int e = 0; e < k; e++) {
        unsigned int j = 0;
        while (cut[j] != startOf[e]) j++;
        unsigned int first = 2 * j, last = 2 * ((j + k - 1) % k) + 1; // the ends on either side of this removed edge
        int secondIsFirst = s->pos[t[2 * e + 1]] == startOf[e];
        end[2 * e] = secondIsFirst ? last : first;
        end[2 * e + 1] = secondIsFirst ? first : last;
    }
    for (unsigned int e = 0; e < k; e++) {
        unsigned int a = end[2 * e + 1], b = end[(2 * e + 2) % (2 * k)];
        partner[a] = b; partner[b] = a;
    }

    // walk the new tour from the longest segment, which will stay where it is
    unsigned int longest = 0, length[LK_MAX_DEPTH + 1] = { 0 };
    for (unsigned int j = 0; j < k; j++) {
        length[j] = (cut[(j + 1) % k] + n - cut[j]) % n;
        if (length[j] > length[longest]) longest = j;
    }
    unsigned int order[LK_MAX_DEPTH + 1], visited = 0, at = 2 * longest;
    do {
        order[visited++] = at; // the end by which the segment is entered
        at = partner[at ^ 1];
    } while (at != 2 * longest && visited < k);
    if (visited < k || at != 2 * longest) return 0;
    if (!perform) return 1;

    // sort the segments into that order with reversals of runs of them
    unsigned int now[LK_MAX_DEPTH + 1] = { 0 }; // segments in tour order, by the end that comes first
    for (unsigned int j = 0; j < k; j++) now[j] = 2 * ((longest + j) % k);
    unsigned int position = cut[(longest + 1) % k];
    for (unsigned int i = 1; i < k; i++) {
        unsigned int j = i, run = 0;
        while ((now[j] | 1) != (order[i] | 1)) j++;
        for (unsigned int x = i; x <= j; x++) run += length[now[x] / 2];
        if (j != i || now[i] != order[i]) {
            apply(s, position, (position + run - 1) % n);
            for (unsigned int x = i, y = j; x <= y; x++, y--) { unsigned int c = now[x] ^ 1; now[x] = now[y] ^ 1; now[y] = c; }
        }
        unsigned int own = length[now[i] / 2];
        if (now[i] != order[i]) { apply(s, position, (position + own - 1) % n); now[i] ^= 1; }
        position = (position + own) % n;
    }
    return 1;
}

static int isRemoved(const unsigned int* t, unsigned int k, unsigned int a, unsigned int b) {
    for (unsigned int e = 0; e < k; e++) if ((t[2 * e] == a && t[2 * e + 1] == b) || (t[2 * e] == b && t[2 * e + 1] == a)) return 1;
    return 0;
}

// t[0..2k-1] are the k removed edges so far, and `open` is the gain up to here: everything removed, minus the k - 1 edges added.
// Looks for the next edge to add at the loose end t[2k-1], and the next one to remove. Applies the first improving move found and returns its gain; 0 if there is none.
static double lkStep(LocalSearch* s, unsigned int* t, unsigned int k, double open) {
    unsigned int loose = t[2 * k - 1], breadth = LK_BREADTH[k - 1], found = 0;
    struct { unsigned int c, d; double open; } best[LK_MAX_BREADTH]; // most promising first
    unsigned int count = NeighbourListCount(s->nl, loose);

    for (unsigned int i = 0; i < count; i++) {
        unsigned int c = NeighbourListGet(s->nl, loose, i);
        double g = open - dist(s, loose, c);
        if (g <= LS_EPS) break; // sorted nearest-first
        if (c == succ(s, loose) || c == pred(s, loose)) continue; // already joined

        for (int side = 0; side < 2; side++) {
            unsigned int d = side ? succ(s, c) : pred(s, c);
            if (isRemoved(t, k, c, d)) continue;
            double next = g + dist(s, c, d);
            double gain = next - dist(s, d, t[0]);
            if (gain > LS_EPS && d != t[0]) {
                t[2 * k] = c; t[2 * k + 1] = d;
                if (reconnect(s, t, k + 1, 1)) {
                    for (unsigned int x = 0; x < 2 * k + 2; x++) push(s, t[x]);
                    return gain;
                }
            }
            unsigned int at = found < breadth ? found++ : breadth;
            while (at > 0 && best[at - 1].open < next) { if (at < breadth) best[at] = best[at - 1]; at--; }
            if (at < breadth) { best[at].c = c; best[at].d = d; best[at].open = next; }
        }
    }
    if (k == LK_MAX_DEPTH) return 0.0;

    for (unsigned int i = 0; i < found; i++) {
        t[2 * k] = best[i].c; t[2 * k + 1] = best[i].d;
        double gain = lkStep(s, t, k + 1, best[i].open);
        if (gain > 0.0) return gain;
    }
    return 0.0;
}

// Tries to find an improving move that gives city c a new edge. Returns the gain (0 if none).
static double tryLinKernighan(LocalSearch* s, unsigned int c) {
    unsigned int t[2 * LK_MAX_DEPTH + 2];
    for (int side = 0; side < 2; side++) {
        t[0] = side ? succ(s, c) : pred(s, c);
        t[1] = c;
        double gain = lkStep(s, t, 1, dist(s, t[0], c));
        if (gain > 0.0) return gain;
    }
    return 0.0;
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
    int traced = s->traced && TraceActive();
    while (s->qCount > 0 && !s->outOfMemory) {
        unsigned int c = s->queue[s->qHead];
        s->qHead = (s->qHead + 1) % s->n;
        s->qCount--;
        s->queued[c] = 0;

        double gain = tryLinKernighan(s, c);
        if (gain == 0.0) gain = tryOrOpt(s, c);
        if (gain > 0.0) {
            total += gain;
            push(s, c);
            if (traced) TraceEmit(s->tour, s->n, s->n, LocalSearchCost(s)); // frame: after move
        }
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
