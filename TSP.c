// TSP.c - command line solver: run chosen algorithms on a TSPLIB file (or a random instance) and report cost, gap and time.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// TSPTest.c compares everything on the built-in graphs; this is the tool for experiments on your own instances. See ./TSP --help.

#include "TravelingSalesmanProblem.h"
#include "headers/AlgorithmRegistry.h"
#include "headers/CVRP.h"
#include "headers/GraphFactory.h"
#include "headers/Timer.h"
#include "headers/TSPLIB.h"

#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <math.h>
#include <unistd.h>

typedef struct {
    const char* file;
    const char* algorithms;
    const char* tourFile;
    unsigned int randomN;
    unsigned int seed;
    unsigned int runs;
    double optimal;         // -1 if unknown
    int csv;
    int force;
} Options;

typedef struct {
    const char* name;
    unsigned int runs;
    double best, sum, sumSquares, seconds;
} Summary;

static void usage(FILE* out) {
    fprintf(out,
        "Usage: TSP (--file FILE | --random N) [options]\n"
        "\n"
        "  -f, --file FILE      TSPLIB instance (.tsp), or a CVRP one (.vrp)\n"
        "  -n, --random N       random Euclidean instance with N cities\n"
        "  -a, --algo LIST      comma-separated ids, or 'all' (default: nn,2opt,lk,grasp,ils)\n"
        "  -s, --seed S         RNG seed (default 1); run r uses seed S + r\n"
        "  -r, --runs R         runs of each stochastic algorithm (default 1)\n"
        "  -o, --optimal COST   known optimum, for the gap; otherwise an exact algorithm's result is used\n"
        "      --csv            one line per run, for tools/plot_results.py\n"
        "  -t, --tour FILE      write the best tour found, in TSPLIB format\n"
        "      --force          also run algorithms above their size limit\n"
        "  -l, --list           list the algorithms\n"
        "  -h, --help           show this message\n"
        "\n"
        "For a CVRP file, --algo is ignored: savings and ruin & recreate are run.\n");
}

static void listAlgorithms(void) {
    printf("%-14s %-26s %-6s %s\n", "ID", "NAME", "EXACT", "MAX N");
    for (unsigned int i = 0; i < NUM_ALGORITHMS; i++) {
        const Algorithm* a = &ALGORITHMS[i];
        printf("%-14s %-26s %-6s ", a->id, a->name, a->isExact ? "yes" : "");
        if (a->maxVertices) printf("%u\n", a->maxVertices);
        else printf("-\n");
    }
}

static int parseUnsigned(const char* text, unsigned int min, unsigned int max, unsigned int* out) {
    char* end;
    errno = 0;
    unsigned long v = strtoul(text, &end, 10);
    if (errno || end == text || *end || text[0] == '-' || v < min || v > max) return 0;
    *out = (unsigned int)v;
    return 1;
}

// Some algorithms print their progress. Silence stdout while they run, so that it carries only our results.
static int silenceStdout(void) {
    fflush(stdout);
    int saved = dup(STDOUT_FILENO), null = open("/dev/null", O_WRONLY);
    if (saved >= 0 && null >= 0) dup2(null, STDOUT_FILENO);
    if (null >= 0) close(null);
    return saved;
}

static void restoreStdout(int saved) {
    if (saved < 0) return;
    fflush(stdout);
    dup2(saved, STDOUT_FILENO);
    close(saved);
}

static void printGap(double cost, double reference) {
    if (reference > 0.0) printf("%.3f", 100.0 * (cost - reference) / reference);
}

static void record(Summary* s, double cost, double seconds) {
    if (s->runs == 0 || cost < s->best) s->best = cost;
    s->runs++;
    s->sum += cost;
    s->sumSquares += cost * cost;
    s->seconds += seconds;
}

static void printSummaries(const Summary* all, unsigned int count, double reference) {
    printf("%-26s %5s %12s %12s %9s %8s %11s\n", "ALGORITHM", "RUNS", "BEST", "MEAN", "STD DEV", "GAP %", "TIME (s)");
    for (unsigned int i = 0; i < count; i++) {
        const Summary* s = &all[i];
        if (s->runs == 0) { printf("%-26s %5s\n", s->name, "-"); continue; }
        double mean = s->sum / s->runs;
        double variance = s->runs > 1 ? (s->sumSquares - s->sum * mean) / (s->runs - 1) : 0.0;
        char gap[32] = "-";
        if (reference > 0.0) snprintf(gap, sizeof(gap), "%.2f", 100.0 * (mean - reference) / reference);
        printf("%-26s %5u %12.2f %12.2f %9.2f %8s %11.4f\n", s->name, s->runs, s->best, mean, sqrt(fmax(0.0, variance)), gap, s->seconds / s->runs);
    }
    printf("\nGAP is that of the mean cost; TIME is the mean per run.\n");
}

static void printCsvRow(const char* instance, unsigned int n, const char* id, unsigned int run, unsigned int seed, double cost, double reference, double seconds) {
    printf("%s,%u,%s,%u,%u,%.6f,", instance, n, id, run, seed, cost);
    printGap(cost, reference);
    printf(",%.6f\n", seconds);
}

static int writeTour(const char* path, const char* name, const Tour* t) {
    FILE* f = fopen(path, "w");
    if (!f) { fprintf(stderr, "Error: cannot write %s.\n", path); return 0; }
    fprintf(f, "NAME : %s\nCOMMENT : cost %.2f\nTYPE : TOUR\nDIMENSION : %u\nTOUR_SECTION\n", name, t->cost, t->numVertices - 1);
    for (unsigned int i = 0; i + 1 < t->numVertices; i++) fprintf(f, "%u\n", t->path[i] + 1);
    fprintf(f, "-1\nEOF\n");
    if (fclose(f) != 0) { fprintf(stderr, "Error: cannot write %s.\n", path); return 0; }
    return 1;
}

// is the tour valid, and is its cost really the sum of its edges?
static int tourIsCorrect(const Graph* g, const Tour* t) {
    unsigned int n = GraphGetNumVertices(g);
    if (!TourInvariant(t, n)) return 0;
    double cost = 0.0;
    for (unsigned int i = 0; i < n; i++) cost += GetEdgeWeight(g, t->path[i], t->path[i + 1]);
    return fabs(cost - t->cost) <= 1e-6 * (1.0 + cost);
}

// marks the algorithms to run; exact ones run first (registry order), so that their optimum is known to the CSV rows of the rest
static int selectAlgorithms(const char* list, char* selected) {
    if (!strcmp(list, "all")) { memset(selected, 1, NUM_ALGORITHMS); return 1; }
    char* copy = strdup(list);
    if (!copy) return 0;
    int count = 0;
    for (char* id = strtok(copy, ","); id; id = strtok(NULL, ",")) {
        const Algorithm* a = AlgorithmFind(id);
        if (!a) { fprintf(stderr, "Error: unknown algorithm '%s' (see --list).\n", id); free(copy); return 0; }
        selected[a - ALGORITHMS] = 1;
        count++;
    }
    free(copy);
    if (!count) fprintf(stderr, "Error: no algorithm given.\n");
    return count > 0;
}

static int solveTSP(const Options* o, const char* name, const Graph* g) {
    unsigned int n = GraphGetNumVertices(g), count = 0;
    char* selected = calloc(NUM_ALGORITHMS, 1);
    Summary* summaries = calloc(NUM_ALGORITHMS, sizeof(Summary));
    Tour* best = NULL;
    double reference = o->optimal;
    int ok = selected && summaries && selectAlgorithms(o->algorithms, selected);

    for (unsigned int i = 0; ok && i < NUM_ALGORITHMS; i++) {
        const Algorithm* a = &ALGORITHMS[i];
        if (!selected[i]) continue;
        if (a->maxVertices && n > a->maxVertices && !o->force) {
            fprintf(stderr, "Skipping %s: %u cities is above its limit of %u (use --force to run it anyway).\n", a->id, n, a->maxVertices);
            continue;
        }
        Summary* s = &summaries[count++];
        s->name = a->name;

        unsigned int runs = a->isStochastic ? o->runs : 1;
        for (unsigned int r = 0; ok && r < runs; r++) {
            srand(o->seed + r);
            int out = silenceStdout();
            double t0 = TimerNow();
            Tour* t = a->solve(g);
            double seconds = TimerNow() - t0;
            restoreStdout(out);

            if (!t) { fprintf(stderr, "%s found no tour.\n", a->id); continue; }
            if (!tourIsCorrect(g, t)) {
                fprintf(stderr, "Error: %s returned an invalid tour (seed %u).\n", a->id, o->seed + r);
                TourDestroy(&t);
                ok = 0;
                break;
            }
            if (a->isExact && reference < 0.0) reference = t->cost;
            record(s, t->cost, seconds);
            if (o->csv) { printCsvRow(name, n, a->id, r, o->seed + r, t->cost, reference, seconds); fflush(stdout); }
            if (!best || t->cost < best->cost) { Tour* previous = best; best = t; t = previous; }
            TourDestroy(&t);
        }
    }

    if (ok && !o->csv && count) printSummaries(summaries, count, reference);
    if (ok && best && o->tourFile) ok = writeTour(o->tourFile, name, best);
    TourDestroy(&best);
    free(selected); free(summaries);
    return ok;
}

static int solveCVRP(const Options* o, const TSPLIBInstance* inst) {
    CVRPInstance in = { inst->graph->g, inst->demand, inst->capacity, inst->depot };
    static const char* const names[2] = { "Clarke-Wright Savings", "Ruin & Recreate" };
    static const char* const ids[2] = { "savings", "ruin-recreate" };
    Summary summaries[2] = { { .name = names[0] }, { .name = names[1] } };
    CVRPSolution* best = NULL;
    int ok = 1;

    for (int method = 0; method < 2 && ok; method++)
        for (unsigned int r = 0; r < (method ? o->runs : 1) && ok; r++) {
            srand(o->seed + r);
            double t0 = TimerNow();
            CVRPSolution* s = method ? CVRP_RuinRecreate(&in, CVRP_ITERATIONS) : CVRP_ClarkeWright(&in);
            double seconds = TimerNow() - t0;
            if (!CVRPSolutionInvariant(&in, s)) {
                if (s) fprintf(stderr, "Error: %s returned an invalid solution.\n", ids[method]);
                CVRPSolutionDestroy(&s);
                ok = 0;
                break;
            }
            record(&summaries[method], s->cost, seconds);
            if (o->csv) printCsvRow(inst->name, inst->dimension, ids[method], r, o->seed + r, s->cost, o->optimal, seconds);
            if (!best || s->cost < best->cost) { CVRPSolution* previous = best; best = s; s = previous; }
            CVRPSolutionDestroy(&s);
        }

    if (ok && !o->csv) {
        printSummaries(summaries, 2, o->optimal);
        printf("\nBest solution: %.2f with %u routes (capacity %u, depot %u)\n", best->cost, best->numRoutes, in.capacity, in.depot + 1);
        for (unsigned int r = 0; r < best->numRoutes; r++) {
            unsigned int load = 0;
            printf("  Route %u:", r + 1);
            for (unsigned int i = best->start[r]; i < best->start[r + 1]; i++) { printf(" %u", best->customers[i] + 1); load += in.demand[best->customers[i]]; }
            printf("  (load %u)\n", load);
        }
    }
    CVRPSolutionDestroy(&best);
    return ok;
}

int main(int argc, char* argv[]) {
    Options o = { .algorithms = "nn,2opt,lk,grasp,ils", .seed = 1, .runs = 1, .optimal = -1.0 };
    enum { OPT_CSV = 256, OPT_FORCE };
    static const struct option longOptions[] = {
        {"file", required_argument, NULL, 'f'}, {"random", required_argument, NULL, 'n'}, {"algo", required_argument, NULL, 'a'},
        {"seed", required_argument, NULL, 's'}, {"runs", required_argument, NULL, 'r'}, {"optimal", required_argument, NULL, 'o'},
        {"csv", no_argument, NULL, OPT_CSV}, {"tour", required_argument, NULL, 't'}, {"force", no_argument, NULL, OPT_FORCE},
        {"list", no_argument, NULL, 'l'}, {"help", no_argument, NULL, 'h'}, {NULL, 0, NULL, 0}
    };

    int c, ok = 1;
    char* end;
    while (ok && (c = getopt_long(argc, argv, "f:n:a:s:r:o:t:lh", longOptions, NULL)) != -1) {
        switch (c) {
            case 'f': o.file = optarg; break;
            case 'n': ok = parseUnsigned(optarg, 3, TSPLIB_MAX_DIMENSION, &o.randomN); break;
            case 'a': o.algorithms = optarg; break;
            case 's': ok = parseUnsigned(optarg, 0, INT_MAX, &o.seed); break;
            case 'r': ok = parseUnsigned(optarg, 1, 100000, &o.runs); break;
            case 'o': o.optimal = strtod(optarg, &end); ok = end != optarg && !*end && o.optimal > 0.0; break;
            case 't': o.tourFile = optarg; break;
            case OPT_CSV: o.csv = 1; break;
            case OPT_FORCE: o.force = 1; break;
            case 'l': listAlgorithms(); return 0;
            case 'h': usage(stdout); return 0;
            default: usage(stderr); return 2;
        }
        if (!ok) fprintf(stderr, "Error: bad value '%s'.\n", optarg);
    }
    if (!ok) return 2;
    if (optind < argc || (o.file != NULL) == (o.randomN != 0)) { usage(stderr); return 2; }

    TSPLIBInstance* inst = NULL;
    NamedGraph* random = NULL;
    char name[64];
    if (o.file) {
        inst = TSPLIBRead(o.file);
        if (!inst) return 1;
        for (char* p = inst->name; *p; p++) if (*p == ',' || *p == '"') *p = '_'; // keep the CSV simple
        snprintf(name, sizeof(name), "%s", inst->name);
    } else {
        srand(o.seed);
        random = CreateRandomEuclideanGraph(o.randomN, 1000.0, 1000.0);
        if (!random) return 1;
        snprintf(name, sizeof(name), "random%u-seed%u", o.randomN, o.seed);
    }

    if (o.csv) printf("instance,n,algorithm,run,seed,cost,gap_percent,seconds\n");
    else printf("%s: %u cities, seed %u\n\n", name, inst ? inst->dimension : o.randomN, o.seed);

    if (inst && inst->demand && o.tourFile) fprintf(stderr, "Warning: --tour is ignored for a CVRP.\n");
    ok = inst && inst->demand ? solveCVRP(&o, inst) : solveTSP(&o, name, inst ? inst->graph->g : random->g);

    TSPLIBDestroy(&inst);
    NamedGraphDestroy(&random);
    return ok ? 0 : 1;
}
