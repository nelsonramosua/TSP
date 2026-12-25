// BranchAndBoundOneTree.c - Solves TSP exactly via Branch & Bound on Held-Karp 1-tree bounds.
//
// Worst case exponential, O(N^2) per 1-tree; in practice it proves optimality for instances far beyond BranchAndBound.c.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// BranchAndBound.c extends a path city by city, and bounds the rest by each city's cheapest edge -- a weak bound.
// Here a node of the search tree is instead a set of edges forced IN and forced OUT of the tour, and the bound is a minimum *1-tree*: a spanning tree over all cities but the root, plus the root's two cheapest edges.
// Every tour is a 1-tree, so the cheapest 1-tree can never cost more than the best tour.
//
// Held & Karp's trick makes that bound very tight: give each city v a multiplier pi[v] and use the weights w(i,j) + pi[i] + pi[j].
// A tour has degree 2 everywhere, so its cost shifts by exactly 2*sum(pi) whatever pi is -- but the cheapest 1-tree changes.
// Raising pi where the tree has degree > 2 and lowering it at the leaves (subgradient ascent) pushes the 1-tree towards a tour and the bound up.
//
// If the 1-tree becomes a tour, the node is solved. Otherwise some city has degree >= 3, and we branch on two of its free tree edges e1, e2:
//     { e1 out }    { e1 in, e2 out }    { e1 in, e2 in }
// which are disjoint and cover every tour. Forcing edges propagates: a city with two edges in loses all others, and one with only two left must use both.

// Resources used:
// Held & Karp, "The Traveling-Salesman Problem and Minimum Spanning Trees: Part II" (1971).
// Volgenant & Jonker, "A branch and bound algorithm for the symmetric traveling salesman problem based on the 1-tree relaxation" (1982).

#include "../../TravelingSalesmanProblem.h"
#include "../../headers/DistanceMatrix.h"
#include "../../headers/OneTree.h"
#include "../../headers/Trace.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROOT 0
#define FREE 0
#define IN 1
#define OUT 2
#define NO_EDGE 1e300           // selection key of a forbidden edge
#define ROOT_ITERATIONS 1000    // subgradient steps at the first node, which starts from pi = 0...
#define NODE_ITERATIONS 40      // ...and at the others, which start from their parent's pi

typedef struct {
    unsigned int n;
    double* D;
    double* key;                // n*n: D, shifted down by a big constant for IN edges, NO_EDGE for OUT ones (drives the tree's edge choices)
    unsigned char* state;       // n*n: FREE / IN / OUT
    double inBonus;             // that big constant
    unsigned int* degIn;        // edges forced IN at each city
    unsigned int* degAvail;     // edges not forced OUT at each city
    unsigned int totalIn;

    unsigned int (*trail)[2];   // edges fixed so far, to undo on backtracking
    size_t trailCount;

    // scratch of oneTree()
    double* dist;
    unsigned int* near;
    unsigned char* inTree;
    unsigned int* rest;         // cities not yet in the tree
    unsigned int* live;         // n*n: live[v*n ..] = the liveCount[v] cities whose edge to v was not OUT when last listed
    unsigned int* liveCount;
    unsigned int (*edges)[2];   // the n edges of the last 1-tree
    unsigned int* degree;
    double* direction;          // smoothed subgradient

    double best;                // incumbent
    unsigned int* bestPath;
    double minImprovement;      // a better tour is better by at least this (1 when every weight is an integer)
    int outOfMemory;
} Search;

static int setEdge(Search* s, unsigned int a, unsigned int b, unsigned char state);

// applies the degree rules at city v; returns 0 on contradiction
static int propagate(Search* s, unsigned int v) {
    if (s->degIn[v] > 2 || s->degAvail[v] < 2) return 0;
    if (s->degIn[v] == 2 && s->degAvail[v] > 2) {
        for (unsigned int u = 0; u < s->n; u++)
            if (u != v && s->state[(size_t)v * s->n + u] == FREE && !setEdge(s, v, u, OUT)) return 0;
    } else if (s->degAvail[v] == 2 && s->degIn[v] < 2) {
        for (unsigned int u = 0; u < s->n; u++)
            if (u != v && s->state[(size_t)v * s->n + u] == FREE && !setEdge(s, v, u, IN)) return 0;
    }
    return 1;
}

// fixes a FREE edge and propagates; returns 0 on contradiction (the trail still allows undoing whatever was done)
static int setEdge(Search* s, unsigned int a, unsigned int b, unsigned char state) {
    size_t ab = (size_t)a * s->n + b, ba = (size_t)b * s->n + a;
    if (s->state[ab] != FREE) return s->state[ab] == state;

    s->state[ab] = s->state[ba] = state;
    s->trail[s->trailCount][0] = a;
    s->trail[s->trailCount++][1] = b;
    if (state == IN) {
        s->key[ab] = s->key[ba] = s->D[ab] - s->inBonus;
        s->degIn[a]++; s->degIn[b]++; s->totalIn++;
    } else {
        s->key[ab] = s->key[ba] = NO_EDGE;
        s->degAvail[a]--; s->degAvail[b]--;
    }
    return propagate(s, a) && propagate(s, b);
}

static void undoTo(Search* s, size_t mark) {
    while (s->trailCount > mark) {
        s->trailCount--;
        unsigned int a = s->trail[s->trailCount][0], b = s->trail[s->trailCount][1];
        size_t ab = (size_t)a * s->n + b, ba = (size_t)b * s->n + a;
        if (s->state[ab] == IN) { s->degIn[a]--; s->degIn[b]--; s->totalIn--; }
        else { s->degAvail[a]++; s->degAvail[b]++; }
        s->state[ab] = s->state[ba] = FREE;
        s->key[ab] = s->key[ba] = s->D[ab];
    }
}

static void addTreeEdge(Search* s, unsigned int count, unsigned int a, unsigned int b, unsigned int* usedIn) {
    s->edges[count][0] = a; s->edges[count][1] = b;
    s->degree[a]++; s->degree[b]++;
    if (s->state[(size_t)a * s->n + b] == IN) (*usedIn)++;
}

// Reduced-cost fixing at the first node rules out most edges for good, so it pays to list the others.
// (Edges ruled out further down stay listed: their key is NO_EDGE.)
static void listLiveEdges(Search* s) {
    for (unsigned int v = 0; v < s->n; v++) {
        s->liveCount[v] = 0;
        for (unsigned int u = 0; u < s->n; u++)
            if (s->state[(size_t)v * s->n + u] != OUT) s->live[(size_t)v * s->n + s->liveCount[v]++] = u;
    }
}

// Minimum 1-tree under the multipliers pi that contains every IN edge and no OUT edge (Prim, O(N^2)).
// Fills edges[] and degree[], and returns the Lagrangian bound. Returns DBL_MAX if there is none, i.e. the node has no tours.
static double oneTree(Search* s, const double* pi) {
    unsigned int n = s->n, count = 0, usedIn = 0;
    double cost = 0.0;
    memset(s->degree, 0, n * sizeof(unsigned int));
    memset(s->inTree, 0, n);
    for (unsigned int v = 0; v < n; v++) s->dist[v] = NO_EDGE;

    unsigned int u = ROOT + 1; // any city but the root
    s->inTree[ROOT] = s->inTree[u] = 1;
    unsigned int left = 0;
    for (unsigned int v = 0; v < n; v++) if (!s->inTree[v]) s->rest[left++] = v;
    while (left > 0) {
        const double* row = s->key + (size_t)u * n;
        const unsigned int* live = s->live + (size_t)u * n;
        for (unsigned int k = 0; k < s->liveCount[u]; k++) {
            unsigned int v = live[k];
            double w = row[v] + pi[u] + pi[v];
            if (!s->inTree[v] && w < s->dist[v]) { s->dist[v] = w; s->near[v] = u; }
        }
        unsigned int next = left;
        double nextDist = NO_EDGE / 2;
        for (unsigned int k = 0; k < left; k++) if (s->dist[s->rest[k]] < nextDist) { nextDist = s->dist[s->rest[k]]; next = k; }
        if (next == left) return DBL_MAX; // disconnected
        u = s->rest[next];
        s->rest[next] = s->rest[--left];
        s->inTree[u] = 1;
        cost += DIST_AT(s->D, n, s->near[u], u) + pi[s->near[u]] + pi[u];
        addTreeEdge(s, count++, s->near[u], u, &usedIn);
    }

    // the root's two cheapest edges
    unsigned int e1 = ROOT, e2 = ROOT;
    double k1 = NO_EDGE / 2, k2 = NO_EDGE / 2;
    for (unsigned int v = 0; v < n; v++) {
        if (v == ROOT) continue;
        double w = s->key[(size_t)ROOT * n + v] + pi[v];
        if (w < k1) { k2 = k1; e2 = e1; k1 = w; e1 = v; }
        else if (w < k2) { k2 = w; e2 = v; }
    }
    if (e2 == ROOT) return DBL_MAX;
    cost += DIST_AT(s->D, n, ROOT, e1) + DIST_AT(s->D, n, ROOT, e2) + 2.0 * pi[ROOT] + pi[e1] + pi[e2];
    addTreeEdge(s, count++, ROOT, e1, &usedIn);
    addTreeEdge(s, count, ROOT, e2, &usedIn);

    if (usedIn != s->totalIn) return DBL_MAX; // the IN edges contain a subtour, so they do not fit in a tree

    for (unsigned int v = 0; v < n; v++) cost -= 2.0 * pi[v];
    return cost;
}

// no tour in a node with this lower bound can beat the incumbent
static int prunes(const Search* s, double bound) {
    return bound > s->best - s->minImprovement + 1e-7 * (1.0 + fabs(s->best));
}

// the current 1-tree has degree 2 everywhere, so it is a tour: record it if it is the best so far
static void recordTour(Search* s) {
    unsigned int n = s->n;
    double cost = 0.0;
    for (unsigned int i = 0; i < n; i++) cost += DIST_AT(s->D, n, s->edges[i][0], s->edges[i][1]);
    if (cost >= s->best) return;

    // near[]/dist[] are free to reuse: collect each city's two tour neighbours
    unsigned int* adj = malloc(2 * (size_t)n * sizeof(unsigned int));
    if (!adj) { s->outOfMemory = 1; return; }
    unsigned int* used = s->near;
    memset(used, 0, n * sizeof(unsigned int));
    for (unsigned int i = 0; i < n; i++) {
        unsigned int a = s->edges[i][0], b = s->edges[i][1];
        adj[2 * a + used[a]++] = b;
        adj[2 * b + used[b]++] = a;
    }
    unsigned int prev = adj[2 * ROOT], cur = ROOT;
    for (unsigned int i = 0; i < n; i++) {
        s->bestPath[i] = cur;
        unsigned int next = adj[2 * cur] == prev ? adj[2 * cur + 1] : adj[2 * cur];
        prev = cur;
        cur = next;
    }
    free(adj);
    s->best = cost;
    TraceEmit(s->bestPath, n, n, cost); // frame: new incumbent
}

// Subgradient ascent from pi, leaving the best multipliers found in pi and their 1-tree in edges[] / degree[].
// Returns 0 when the node is finished: pruned, infeasible or solved.
static int ascend(Search* s, double* pi, double* trial, unsigned int iterations) {
    unsigned int n = s->n;
    double bestBound = -DBL_MAX, lambda = 2.0;
    unsigned int sinceImprovement = 0, patience = iterations / 20 + 2;
    memcpy(trial, pi, n * sizeof(double));
    memset(s->direction, 0, n * sizeof(double));

    for (unsigned int it = 0; it < iterations; it++) {
        double bound = oneTree(s, trial);
        if (bound == DBL_MAX || prunes(s, bound)) return 0;

        double norm = 0.0;
        for (unsigned int v = 0; v < n; v++) { double d = (double)s->degree[v] - 2.0; norm += d * d; }
        if (norm == 0.0) { recordTour(s); return 0; } // optimal for this node

        if (bound > bestBound + 1e-9 * (1.0 + fabs(bound))) {
            bestBound = bound;
            sinceImprovement = 0;
            memcpy(pi, trial, n * sizeof(double));
        } else if (++sinceImprovement >= patience) {
            lambda /= 2.0;
            sinceImprovement = 0;
            if (lambda < 1e-3) break;
        }

        double target = s->best != DBL_MAX ? s->best : bound + 0.1 * fabs(bound) + 1.0;
        double step = lambda * (target - bound) / norm;
        for (unsigned int v = 0; v < n; v++) {
            s->direction[v] = 0.7 * ((double)s->degree[v] - 2.0) + 0.3 * s->direction[v];
            trial[v] += step * s->direction[v];
        }
    }

    oneTree(s, pi); // rebuild the best tree, which is the one to branch on
    return 1;
}

// Fixes edges that no better tour can treat otherwise, judging by the 1-tree in edges[] and its multipliers pi (O(N^2)):
//   - an edge outside the tree forces out the most expensive edge on the tree path between its ends; if that alone lifts the bound over the incumbent, it goes OUT;
//   - a tree edge whose cheapest replacement lifts it as much goes IN.
// Also leaves in rise[i] how much the bound rises without the tree edge edges[i]. Returns 0 on contradiction.
static int fixByReducedCost(Search* s, const double* pi, double bound, double* rise) {
    unsigned int n = s->n;
    for (unsigned int i = 0; i < n; i++) rise[i] = NO_EDGE;

    // adjacency of the spanning tree (all but the root's two edges, which are the last two)
    unsigned int treeEdges = n - 2;
    unsigned int* start = calloc(n + 2, sizeof(unsigned int));
    unsigned int (*adj)[2] = malloc(2 * (size_t)n * sizeof(unsigned int[2]));  // neighbour, edge
    unsigned int* stack = malloc(n * sizeof(unsigned int));
    unsigned int* worst = malloc(n * sizeof(unsigned int));             // most expensive tree edge on the path from the source
    unsigned int* parent = malloc(n * sizeof(unsigned int));
    unsigned char* kind = malloc((size_t)n * n);                        // edges to fix; fixing them only at the end keeps edges[] and the keys consistent
    int ok = start && adj && stack && worst && parent && kind;
    if (!ok) { s->outOfMemory = 1; goto done; }
    memset(kind, FREE, (size_t)n * n);

    for (unsigned int i = 0; i < treeEdges; i++) { start[s->edges[i][0] + 2]++; start[s->edges[i][1] + 2]++; }
    for (unsigned int v = 2; v < n + 2; v++) start[v] += start[v - 1];
    for (unsigned int i = 0; i < treeEdges; i++)
        for (int side = 0; side < 2; side++) {
            unsigned int at = start[s->edges[i][side] + 1]++;
            adj[at][0] = s->edges[i][1 - side];
            adj[at][1] = i;
        }

#define REDUCED(a, b) (DIST_AT(s->D, n, a, b) + pi[a] + pi[b])
#define TREE_COST(i) REDUCED(s->edges[i][0], s->edges[i][1])
    for (unsigned int source = 0; source < n; source++) {
        if (source == ROOT) continue;
        unsigned int top = 0;
        stack[top++] = source; parent[source] = source; worst[source] = n;
        while (top > 0) {
            unsigned int v = stack[--top];
            for (unsigned int k = start[v]; k < start[v + 1]; k++) {
                unsigned int u = adj[k][0], e = adj[k][1];
                if (u == parent[v]) continue;
                parent[u] = v;
                // edges forced IN cannot leave the tree
                int isIn = s->state[(size_t)v * n + u] == IN;
                worst[u] = isIn ? worst[v] : (worst[v] == n || TREE_COST(e) > TREE_COST(worst[v])) ? e : worst[v];
                stack[top++] = u;
                if (parent[u] == source || u < source || s->state[(size_t)source * n + u] != FREE) continue;
                if (worst[u] == n) { kind[(size_t)source * n + u] = OUT; continue; } // closes a cycle of IN edges
                if (prunes(s, bound + REDUCED(source, u) - TREE_COST(worst[u]))) kind[(size_t)source * n + u] = OUT;
            }
        }
        // replacement of each tree edge: the cheapest non-tree edge across the cut it leaves. For a path edge that is found by walking the path.
        for (unsigned int u = source + 1; u < n; u++) {
            if (u == ROOT || parent[u] == source || s->state[(size_t)source * n + u] != FREE) continue;
            double w = REDUCED(source, u);
            for (unsigned int v = u; v != source; v = parent[v])
                for (unsigned int k = start[v]; k < start[v + 1]; k++)
                    if (adj[k][0] == parent[v]) { double r = w - TREE_COST(adj[k][1]); if (r < rise[adj[k][1]]) rise[adj[k][1]] = r; break; }
        }
    }

    // the root's edges: compare with its second cheapest (to go OUT) and third cheapest (to go IN)
    unsigned int r1 = s->edges[n - 2][1], r2 = s->edges[n - 1][1];
    unsigned int leaves = s->state[(size_t)ROOT * n + r2] == IN ? r1 : r2;
    double third = NO_EDGE;
    for (unsigned int v = 0; v < n; v++) {
        if (v == ROOT || v == r1 || v == r2 || s->state[(size_t)ROOT * n + v] != FREE) continue;
        double w = REDUCED(ROOT, v);
        if (w < third) third = w;
        if (prunes(s, bound + w - REDUCED(ROOT, leaves))) kind[(size_t)ROOT * n + v] = OUT;
    }
    rise[n - 2] = third - REDUCED(ROOT, r1);
    rise[n - 1] = third - REDUCED(ROOT, r2);
#undef TREE_COST
#undef REDUCED

    for (unsigned int i = 0; i < n; i++) {
        unsigned int a = s->edges[i][0], b = s->edges[i][1];
        if (s->state[(size_t)a * n + b] == FREE && prunes(s, bound + rise[i])) kind[(size_t)a * n + b] = IN;
    }
    for (unsigned int a = 0; a < n && ok; a++)
        for (unsigned int b = 0; b < n && ok; b++)
            if (kind[(size_t)a * n + b] != FREE) ok = setEdge(s, a, b, kind[(size_t)a * n + b]);
done:
    free(start); free(adj); free(stack); free(worst); free(parent); free(kind);
    return ok;
}

static void branch(Search* s, const double* parentPi, unsigned int iterations) {
    unsigned int n = s->n;
    double* pi = malloc(3 * (size_t)n * sizeof(double)); // multipliers, scratch, rises
    if (!pi) { s->outOfMemory = 1; return; }
    memcpy(pi, parentPi, n * sizeof(double));

    if (!ascend(s, pi, pi + n, iterations)) { free(pi); return; }

    // fix what can be fixed; if that changed anything, the bound may improve too
    double* rise = pi + 2 * (size_t)n;
    size_t before = s->trailCount;
    if (!fixByReducedCost(s, pi, oneTree(s, pi), rise)) { free(pi); return; }
    if (iterations == ROOT_ITERATIONS) listLiveEdges(s);
    if (s->trailCount > before) {
        if (!ascend(s, pi, pi + n, NODE_ITERATIONS)) { free(pi); return; }
        before = s->trailCount;
        if (!fixByReducedCost(s, pi, oneTree(s, pi), rise)) { free(pi); return; }
        if (s->trailCount > before && !ascend(s, pi, pi + n, NODE_ITERATIONS)) { free(pi); return; }
        // edges[] may have changed: rises are now only a guide, which is all that branching needs
    }

    // branch at the city of degree > 2 whose two best free tree edges raise the bound most when removed
    unsigned int city = n, e1 = n, e2 = n;
    double bestScore = -1.0;
    for (unsigned int v = 0; v < n; v++) {
        if (s->degree[v] <= 2) continue;
        unsigned int a1 = n, a2 = n;
        double r1 = -DBL_MAX, r2 = -DBL_MAX;
        for (unsigned int i = 0; i < n; i++) {
            unsigned int a = s->edges[i][0], b = s->edges[i][1];
            if ((a != v && b != v) || s->state[(size_t)a * n + b] != FREE) continue;
            unsigned int other = a == v ? b : a;
            if (rise[i] > r1) { r2 = r1; a2 = a1; r1 = rise[i]; a1 = other; }
            else if (rise[i] > r2) { r2 = rise[i]; a2 = other; }
        }
        // (two exist: at most one of its 3+ tree edges can be IN, else propagation would have removed the rest)
        double score = fmin(r1, NO_EDGE) + fmin(r2, NO_EDGE);
        if (city == n || score > bestScore) { bestScore = score; city = v; e1 = a1; e2 = a2; }
    }

    size_t mark = s->trailCount;
    if (setEdge(s, city, e1, IN) && setEdge(s, city, e2, IN)) branch(s, pi, NODE_ITERATIONS);
    undoTo(s, mark);
    if (!s->outOfMemory && setEdge(s, city, e1, IN) && setEdge(s, city, e2, OUT)) branch(s, pi, NODE_ITERATIONS);
    undoTo(s, mark);
    if (!s->outOfMemory && setEdge(s, city, e1, OUT)) branch(s, pi, NODE_ITERATIONS);
    undoTo(s, mark);

    free(pi);
}

static void searchFree(Search* s) {
    free(s->D); free(s->key); free(s->state); free(s->degIn); free(s->degAvail); free(s->trail); free(s->dist);
    free(s->near); free(s->inTree); free(s->rest); free(s->live); free(s->liveCount); free(s->edges); free(s->degree); free(s->direction); free(s->bestPath);
}

// allocates everything, and takes the edges the graph lacks as OUT; returns 0 if out of memory (still call searchFree)
static int searchInit(Search* s, const Graph* g) {
    unsigned int n = GraphGetNumVertices(g);
    size_t nn = (size_t)n * n;
    double* D = DistanceMatrixBuild(g);
    *s = (Search){ .n = n, .D = D, .best = DBL_MAX, .minImprovement = 1.0 };
    s->key = malloc(nn * sizeof(double));
    s->state = calloc(nn, 1);
    s->degIn = calloc(n, sizeof(unsigned int));
    s->degAvail = calloc(n, sizeof(unsigned int));
    s->trail = malloc(nn / 2 * sizeof(*s->trail));
    s->dist = malloc(n * sizeof(double));
    s->near = malloc(n * sizeof(unsigned int));
    s->inTree = malloc(n);
    s->rest = malloc(n * sizeof(unsigned int));
    s->live = malloc(nn * sizeof(unsigned int));
    s->liveCount = malloc(n * sizeof(unsigned int));
    s->edges = malloc(n * sizeof(*s->edges));
    s->degree = malloc(n * sizeof(unsigned int));
    s->direction = malloc(n * sizeof(double));
    s->bestPath = malloc(n * sizeof(unsigned int));
    if (!D || !s->key || !s->state || !s->degIn || !s->degAvail || !s->trail || !s->dist || !s->near || !s->inTree || !s->rest || !s->live
        || !s->liveCount || !s->edges || !s->degree || !s->direction || !s->bestPath) return 0;

    double maxWeight = 0.0;
    for (unsigned int a = 0; a < n; a++)
        for (unsigned int b = 0; b < n; b++) {
            size_t ab = (size_t)a * n + b;
            if (a == b || D[ab] == DBL_MAX) { s->key[ab] = NO_EDGE; s->state[ab] = OUT; continue; }
            s->key[ab] = D[ab];
            s->degAvail[a]++;
            if (D[ab] > maxWeight) maxWeight = D[ab];
            if (D[ab] != floor(D[ab])) s->minImprovement = 0.0;
        }
    s->inBonus = 1e6 * (maxWeight + 1.0);
    return 1;
}

int OneTree_UsefulEdges(const Graph* g, double upperBound, unsigned char* useful) {
    Search s;
    unsigned int n = GraphGetNumVertices(g);
    double* pi = calloc(3 * (size_t)n, sizeof(double));
    int ok = searchInit(&s, g) && pi, open = 0;
    if (ok) {
        s.best = upperBound;
        open = 1;
        for (unsigned int v = 0; v < n && open; v++) open = propagate(&s, v);
        listLiveEdges(&s);
        open = open && ascend(&s, pi, pi + n, ROOT_ITERATIONS) && fixByReducedCost(&s, pi, oneTree(&s, pi), pi + 2 * (size_t)n);
        // (if a tour turned up on the way that beats upperBound, leave it for the caller to find: keep every edge)
        int beaten = s.best < upperBound;
        for (size_t i = 0; i < (size_t)n * n; i++) useful[i] = beaten ? s.D[i] != DBL_MAX && i % (n + 1) != 0 : open && s.state[i] != OUT;
        open = open || beaten;
        ok = !s.outOfMemory;
    }
    searchFree(&s);
    free(pi);
    return !ok ? -1 : open;
}

Tour* BranchAndBoundOneTree_FindTour(const Graph* g) {
    unsigned int n = GraphGetNumVertices(g);
    if (n < 2) return NULL;
    if (n < 4) return NearestNeighbour_FindTour(g, 0); // at most one distinct tour

    Search s;
    double* pi = calloc(n, sizeof(double));
    Tour* tour = NULL;
    if (searchInit(&s, g) && pi) {
        // a strong incumbent is what makes the bounds prune
        Tour* start = IteratedLocalSearch_FindTour(g);
        if (start) {
            s.best = start->cost;
            memcpy(s.bestPath, start->path, n * sizeof(unsigned int));
            TourDestroy(&start);
        }

        int feasible = 1;
        for (unsigned int v = 0; v < n && feasible; v++) feasible = propagate(&s, v);
        listLiveEdges(&s);
        if (feasible) branch(&s, pi, ROOT_ITERATIONS);

        if (s.outOfMemory) fprintf(stderr, "Error: Branch & Bound (1-tree) ran out of memory.\n"); // the incumbent is not proven optimal
        else if (s.best == DBL_MAX) fprintf(stderr, "Warning: the graph has no Hamiltonian cycle.\n");
        else if ((tour = TourCreate(n)) != NULL) {
            memcpy(tour->path, s.bestPath, n * sizeof(unsigned int));
            tour->path[n] = tour->path[0];
            tour->cost = s.best;
        }
    }
    searchFree(&s);
    free(pi);
    return tour;
}
