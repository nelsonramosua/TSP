// TSPLIB.c - reads TSPLIB instance files.
// See TSPLIB.h for what is supported.
//
// O(N^2) (it builds a complete graph).
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "../../headers/TSPLIB.h"

#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { EW_NONE, EW_EUC_2D, EW_CEIL_2D, EW_MAN_2D, EW_MAX_2D, EW_GEO, EW_ATT, EW_EXPLICIT } WeightType;
typedef enum { EF_NONE, EF_FULL, EF_UPPER_ROW, EF_LOWER_ROW, EF_UPPER_DIAG, EF_LOWER_DIAG } WeightFormat;

typedef struct { const char* name; int value; } Keyword;

static const Keyword WEIGHT_TYPES[] = {
    {"EUC_2D", EW_EUC_2D}, {"CEIL_2D", EW_CEIL_2D}, {"MAN_2D", EW_MAN_2D}, {"MAX_2D", EW_MAX_2D},
    {"GEO", EW_GEO}, {"ATT", EW_ATT}, {"EXPLICIT", EW_EXPLICIT}, {NULL, 0}
};
static const Keyword WEIGHT_FORMATS[] = {
    {"FULL_MATRIX", EF_FULL}, {"UPPER_ROW", EF_UPPER_ROW}, {"LOWER_ROW", EF_LOWER_ROW},
    {"UPPER_DIAG_ROW", EF_UPPER_DIAG}, {"LOWER_DIAG_ROW", EF_LOWER_DIAG}, {NULL, 0}
};

// everything collected while parsing
typedef struct {
    FILE* f;
    const char* file;
    TSPLIBInstance* inst;
    WeightType type;
    WeightFormat format;
    double* W;              // N*N, EXPLICIT only
    int hasDemand;
    int hasCapacity;
} Parser;

static int fail(const Parser* p, const char* message, const char* detail) {
    fprintf(stderr, "Error: %s: %s%s%s\n", p->file, message, detail ? ": " : "", detail ? detail : "");
    return 0;
}

static int lookup(const Keyword* table, const char* name) {
    for (; table->name; table++) if (!strcmp(table->name, name)) return table->value;
    return 0;
}

// strips leading/trailing whitespace (and the '\r' of DOS files) in place
static char* trim(char* s) {
    while (isspace((unsigned char)*s)) s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
    return s;
}

// reads a 1-based node id into a 0-based index
static int readNode(const Parser* p, unsigned int* out) {
    long id;
    if (fscanf(p->f, "%ld", &id) != 1 || id < 1 || (unsigned long)id > p->inst->dimension) return 0;
    *out = (unsigned int)(id - 1);
    return 1;
}

static int readCoords(Parser* p) {
    TSPLIBInstance* in = p->inst;
    unsigned int n = in->dimension;
    if (in->x) return fail(p, "duplicate coordinate section", NULL);

    char* seen = calloc(n, 1);
    in->x = malloc(n * sizeof(double));
    in->y = malloc(n * sizeof(double));
    if (!seen || !in->x || !in->y) { free(seen); return fail(p, "out of memory", NULL); }

    for (unsigned int i = 0; i < n; i++) {
        unsigned int v;
        double x, y;
        if (!readNode(p, &v) || seen[v] || fscanf(p->f, "%lf %lf", &x, &y) != 2 || !isfinite(x) || !isfinite(y)) {
            free(seen);
            return fail(p, "bad or incomplete coordinate section", NULL);
        }
        seen[v] = 1;
        in->x[v] = x;
        in->y[v] = y;
    }
    free(seen);
    return 1;
}

static int readWeights(Parser* p) {
    unsigned int n = p->inst->dimension;
    if (p->format == EF_NONE) return fail(p, "EDGE_WEIGHT_SECTION without a supported EDGE_WEIGHT_FORMAT", NULL);
    if (p->W) return fail(p, "duplicate EDGE_WEIGHT_SECTION", NULL);

    p->W = malloc((size_t)n * n * sizeof(double));
    if (!p->W) return fail(p, "out of memory", NULL);

    for (unsigned int i = 0; i < n; i++) {
        // columns [from, to) that the format lists for row i
        unsigned int from = 0, to = n;
        switch (p->format) {
            case EF_UPPER_ROW:  from = i + 1; break;
            case EF_UPPER_DIAG: from = i;     break;
            case EF_LOWER_ROW:  to = i;       break;
            case EF_LOWER_DIAG: to = i + 1;   break;
            default: break;
        }
        for (unsigned int j = from; j < to; j++) {
            double w;
            if (fscanf(p->f, "%lf", &w) != 1 || !isfinite(w) || w < 0.0) return fail(p, "bad or incomplete EDGE_WEIGHT_SECTION", NULL);
            p->W[(size_t)i * n + j] = w;
            if (p->format != EF_FULL) p->W[(size_t)j * n + i] = w;
        }
    }

    if (p->format == EF_FULL)
        for (unsigned int i = 0; i < n; i++)
            for (unsigned int j = i + 1; j < n; j++)
                if (p->W[(size_t)i * n + j] != p->W[(size_t)j * n + i])
                    return fail(p, "the matrix is asymmetric (ATSP is not supported)", NULL);
    return 1;
}

static int readDemands(Parser* p) {
    TSPLIBInstance* in = p->inst;
    if (in->demand) return fail(p, "duplicate DEMAND_SECTION", NULL);
    in->demand = calloc(in->dimension, sizeof(unsigned int));
    if (!in->demand) return fail(p, "out of memory", NULL);

    for (unsigned int i = 0; i < in->dimension; i++) {
        unsigned int v;
        long d;
        if (!readNode(p, &v) || fscanf(p->f, "%ld", &d) != 1 || d < 0 || d > INT_MAX) return fail(p, "bad or incomplete DEMAND_SECTION", NULL);
        in->demand[v] = (unsigned int)d;
    }
    p->hasDemand = 1;
    return 1;
}

static int readDepot(Parser* p) {
    long terminator;
    if (!readNode(p, &p->inst->depot)) return fail(p, "bad DEPOT_SECTION", NULL);
    if (fscanf(p->f, "%ld", &terminator) != 1 || terminator != -1) return fail(p, "only a single depot is supported", NULL);
    return 1;
}

// "KEY : value" lines, and the data sections they introduce
static int parse(Parser* p) {
    TSPLIBInstance* in = p->inst;
    char line[512];

    while (fgets(line, sizeof(line), p->f)) {
        char* key = trim(line);
        if (!*key) continue;
        char* value = strchr(key, ':');
        if (value) { *value++ = '\0'; value = trim(value); key = trim(key); }

        if (!strcmp(key, "EOF")) break;

        size_t len = strlen(key);
        if (len > 8 && !strcmp(key + len - 8, "_SECTION")) {
            if (in->dimension == 0) return fail(p, "data section before DIMENSION", key);
            int ok;
            if (!strcmp(key, "NODE_COORD_SECTION")) ok = readCoords(p);
            else if (!strcmp(key, "EDGE_WEIGHT_SECTION")) ok = readWeights(p);
            else if (!strcmp(key, "DEMAND_SECTION")) ok = readDemands(p);
            else if (!strcmp(key, "DEPOT_SECTION")) ok = readDepot(p);
            else if (!strcmp(key, "DISPLAY_DATA_SECTION")) ok = readCoords(p);
            else return fail(p, "unsupported section", key);
            if (!ok) return 0;
            continue;
        }

        if (!value) return fail(p, "unexpected line", key);

        if (!strcmp(key, "NAME")) snprintf(in->name, sizeof(in->name), "%.*s", (int)sizeof(in->name) - 1, value);
        else if (!strcmp(key, "TYPE")) {
            // some files append a comment after the type, e.g. "TSP (M.~Hofmeister)"
            if (strncmp(value, "TSP", 3) != 0 && strncmp(value, "CVRP", 4) != 0) return fail(p, "unsupported TYPE", value);
        }
        else if (!strcmp(key, "DIMENSION")) {
            long n = strtol(value, NULL, 10);
            if (in->dimension) return fail(p, "duplicate DIMENSION", NULL);
            if (n < 2 || n > TSPLIB_MAX_DIMENSION) return fail(p, "unsupported DIMENSION", value);
            in->dimension = (unsigned int)n;
        }
        else if (!strcmp(key, "CAPACITY")) {
            long c = strtol(value, NULL, 10);
            if (c < 1 || c > INT_MAX) return fail(p, "bad CAPACITY", value);
            in->capacity = (unsigned int)c;
            p->hasCapacity = 1;
        }
        else if (!strcmp(key, "EDGE_WEIGHT_TYPE")) {
            p->type = (WeightType)lookup(WEIGHT_TYPES, value);
            if (p->type == EW_NONE) return fail(p, "unsupported EDGE_WEIGHT_TYPE", value);
        }
        else if (!strcmp(key, "EDGE_WEIGHT_FORMAT")) {
            p->format = (WeightFormat)lookup(WEIGHT_FORMATS, value);
            if (p->format == EF_NONE && strcmp(value, "FUNCTION") != 0) return fail(p, "unsupported EDGE_WEIGHT_FORMAT", value);
        }
        else if (!strcmp(key, "NODE_COORD_TYPE") && !strcmp(value, "THREED_COORDS")) return fail(p, "unsupported NODE_COORD_TYPE", value);
        // COMMENT, DISPLAY_DATA_TYPE, ...: nothing to do
    }
    return 1;
}

// TSPLIB's DDD.MM (degrees.minutes) to radians; its PI is deliberately this short
static double geoRadians(double c) {
    const double pi = 3.141592;
    double deg = trunc(c);
    return pi * (deg + 5.0 * (c - deg) / 3.0) / 180.0;
}

static double nodeDistance(WeightType type, double x1, double y1, double x2, double y2) {
    double dx = x1 - x2, dy = y1 - y2;
    switch (type) {
        case EW_EUC_2D:  return floor(sqrt(dx * dx + dy * dy) + 0.5);
        case EW_CEIL_2D: return ceil(sqrt(dx * dx + dy * dy));
        case EW_MAN_2D:  return floor(fabs(dx) + fabs(dy) + 0.5);
        case EW_MAX_2D:  return fmax(floor(fabs(dx) + 0.5), floor(fabs(dy) + 0.5));
        case EW_ATT:     return ceil(sqrt((dx * dx + dy * dy) / 10.0)); // "round to nearest, then never below the real value" is ceil
        case EW_GEO: {
            const double rrr = 6378.388;
            double lat1 = geoRadians(x1), lon1 = geoRadians(y1), lat2 = geoRadians(x2), lon2 = geoRadians(y2);
            double q1 = cos(lon1 - lon2), q2 = cos(lat1 - lat2), q3 = cos(lat1 + lat2);
            double c = 0.5 * ((1.0 + q1) * q2 - (1.0 - q1) * q3);
            return floor(rrr * acos(fmax(-1.0, fmin(1.0, c))) + 1.0);
        }
        default: return 0.0;
    }
}

static int buildGraph(Parser* p) {
    TSPLIBInstance* in = p->inst;
    unsigned int n = in->dimension;

    if (n == 0) return fail(p, "missing DIMENSION", NULL);
    if (p->type == EW_NONE) return fail(p, "missing EDGE_WEIGHT_TYPE", NULL);
    if (p->type == EW_EXPLICIT && !p->W) return fail(p, "missing EDGE_WEIGHT_SECTION", NULL);
    if (p->type != EW_EXPLICIT && !in->x) return fail(p, "missing NODE_COORD_SECTION", NULL);
    if (p->hasDemand != p->hasCapacity) return fail(p, "a CVRP needs both CAPACITY and DEMAND_SECTION", NULL);

    in->graph = NamedGraphCreate(n);
    if (!in->graph) return fail(p, "out of memory", NULL);

    // Both loops run downwards on purpose: adjacency lists are sorted linked lists, so every insertion lands at the head (O(1)).
    // Upwards, each one would walk the whole list, making this O(N^3).
    for (unsigned int i = n; i-- > 0;)
        for (unsigned int j = n; j-- > i + 1;) {
            double w = p->W ? p->W[(size_t)i * n + j] : nodeDistance(p->type, in->x[i], in->y[i], in->x[j], in->y[j]);
            GraphAddWeightedEdge(in->graph->g, i, j, w);
        }
    return 1;
}

TSPLIBInstance* TSPLIBRead(const char* path) {
    Parser p = { .file = path };
    p.f = fopen(path, "r");
    if (!p.f) { fprintf(stderr, "Error: cannot open %s.\n", path); return NULL; }

    p.inst = calloc(1, sizeof(TSPLIBInstance));
    if (!p.inst) { fclose(p.f); return NULL; }

    int ok = parse(&p) && buildGraph(&p);
    fclose(p.f);
    free(p.W);
    if (!ok) TSPLIBDestroy(&p.inst);
    return p.inst;
}

void TSPLIBDestroy(TSPLIBInstance** p) {
    if (!p || !*p) return;
    NamedGraphDestroy(&(*p)->graph);
    free((*p)->x); free((*p)->y); free((*p)->demand);
    free(*p);
    *p = NULL;
}