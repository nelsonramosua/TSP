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
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
    const char* file;
    const char* algorithms;
    const char* tourFile;
    unsigned int randomN;
    unsigned int seed;
    unsigned int runs;
    unsigned int jobs;
    double seconds;         // time limit per run; 0 = none
    double optimal;         // -1 if unknown
    int csv;
    int force;
} Options;

typedef struct {
    const char* name;
    unsigned int runs;
    double best, sum, sumSquares, seconds;
} Summary;

// What to solve: a graph, and for a vehicle routing problem also the rest of it.
typedef struct {
    const char* name;
    const Graph* g;
    const CVRPInstance* cvrp;   // NULL for a TSP
} Problem;

// One row of the results: a TSP algorithm, or one of the two CVRP methods.
typedef struct {
    const char* id;
    const char* name;
    const Algorithm* algorithm; // NULL for a CVRP
    int isExact;
    int isStochastic;
} Method;

typedef struct {
    const Method* method;
    unsigned int run;
} Task;

typedef struct {
    double cost, seconds;
    unsigned int* sequence;     // the tour's n cities; for a CVRP, each route's customers followed by the depot
    unsigned int length;
    enum { SOLVED, NO_SOLUTION, WRONG_SOLUTION, CRASHED } status;
} Result; // (in this order it has no padding, whose bytes would reach the workers' files uninitialised)

static void usage(FILE* out) {
    fprintf(out,
        "Usage: TSP (--file FILE | --random N) [options]\n"
        "\n"
        "  -f, --file FILE      TSPLIB instance (.tsp, .atsp, .vrp), or Solomon's (.txt)\n"
        "  -n, --random N       random Euclidean instance with N cities\n"
        "  -a, --algo LIST      comma-separated ids, or 'all' (default: nn,2opt,lk,grasp,ils)\n"
        "  -s, --seed S         RNG seed (default 1); run r uses seed S + r\n"
        "  -r, --runs R         runs of each stochastic algorithm (default 1)\n"
        "      --time SECONDS   time limit per run of the stochastic algorithms: they use it all, restarting if need be\n"
        "  -j, --jobs N         runs to do at the same time (default 1); times get longer if the CPU has fewer free cores\n"
        "  -o, --optimal COST   known optimum, for the gap; otherwise an exact algorithm's result is used\n"
        "      --csv            one line per run, for tools/plot_results.py\n"
        "  -t, --tour FILE      write the best tour found, in TSPLIB format\n"
        "      --force          also run algorithms above their size limit\n"
        "  -l, --list           list the algorithms\n"
        "  -h, --help           show this message\n"
        "\n"
        "For an ATSP (.atsp), only held-karp, nn and ils apply. For a CVRP (.vrp, or .txt with time windows),\n"
        "--algo is ignored: savings and ruin & recreate are run.\n");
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

static int writeTour(const char* path, const char* name, const Result* t) {
    FILE* f = fopen(path, "w");
    if (!f) { fprintf(stderr, "Error: cannot write %s.\n", path); return 0; }
    fprintf(f, "NAME : %s\nCOMMENT : cost %.2f\nTYPE : TOUR\nDIMENSION : %u\nTOUR_SECTION\n", name, t->cost, t->length);
    for (unsigned int i = 0; i < t->length; i++) fprintf(f, "%u\n", t->sequence[i] + 1);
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

// one run of a TSP algorithm; with a time limit, stochastic ones without a use for it are restarted, and the best tour is kept
static Tour* runAlgorithm(const Algorithm* a, const Graph* g, double limit) {
    if (limit <= 0.0 || !a->isStochastic) return a->solve(g);
    if (a->solveFor) return a->solveFor(g, limit);

    Tour* best = NULL;
    double start = TimerNow(), before = start;
    while (1) {
        Tour* t = a->solve(g);
        if (t && (!best || t->cost < best->cost)) { Tour* previous = best; best = t; t = previous; }
        TourDestroy(&t);
        double now = TimerNow();
        double last = now - before;
        before = now;
        if (now - start + last > limit) break; // another one would not fit
    }
    return best;
}

static Result solveTask(const Problem* p, const Task* task, const Options* o) {
    Result r = { .status = NO_SOLUTION };
    const Method* m = task->method;
    unsigned int n = GraphGetNumVertices(p->g);
    srand(o->seed + task->run);
    int out = silenceStdout();

    if (m->algorithm) {
        double t0 = TimerNow();
        Tour* t = runAlgorithm(m->algorithm, p->g, o->seconds);
        r.seconds = TimerNow() - t0;
        r.sequence = malloc(n * sizeof(unsigned int));
        if (t && r.sequence) {
            r.status = tourIsCorrect(p->g, t) ? SOLVED : WRONG_SOLUTION;
            r.cost = t->cost;
            r.length = n;
            if (r.status == SOLVED) memcpy(r.sequence, t->path, n * sizeof(unsigned int));
        }
        TourDestroy(&t);
    } else {
        double t0 = TimerNow();
        CVRPSolution* s = m->isStochastic ? CVRP_RuinRecreate(p->cvrp, CVRP_ITERATIONS, o->seconds) : CVRP_ClarkeWright(p->cvrp);
        r.seconds = TimerNow() - t0;
        r.sequence = malloc(2 * (size_t)n * sizeof(unsigned int));
        if (s && r.sequence) {
            r.status = CVRPSolutionInvariant(p->cvrp, s) ? SOLVED : WRONG_SOLUTION;
            r.cost = s->cost;
            for (unsigned int k = 0; r.status == SOLVED && k < s->numRoutes; k++) {
                for (unsigned int i = s->start[k]; i < s->start[k + 1]; i++) r.sequence[r.length++] = s->customers[i];
                r.sequence[r.length++] = p->cvrp->depot;
            }
        }
        CVRPSolutionDestroy(&s);
    }
    restoreStdout(out);
    return r;
}

// ---- running tasks, one after the other or several at a time

// Children hand their result over in an unnamed temporary file: unlike a pipe, it never makes them wait for us to read it.
typedef struct {
    pid_t pid;                  // 0 = free slot
    unsigned int task;
    FILE* channel;
} Worker;

static int startWorker(Worker* w, const Problem* p, const Task* tasks, unsigned int index, const Options* o) {
    w->task = index;
    w->channel = tmpfile();
    if (!w->channel) return 0;
    fflush(NULL); // or the child would inherit, and print again, what is still buffered
    w->pid = fork();
    if (w->pid < 0) { fclose(w->channel); w->pid = 0; return 0; }
    if (w->pid == 0) {
        Result r = solveTask(p, &tasks[index], o);
        int ok = fwrite(&r, sizeof(r), 1, w->channel) == 1 && fwrite(r.sequence, sizeof(unsigned int), r.length, w->channel) == r.length;
        ok = fflush(w->channel) == 0 && ok;
        _exit(ok ? 0 : 1);
    }
    return 1;
}

static void finishWorker(Worker* w, int status, Result* r) {
    *r = (Result){ .status = CRASHED };
    rewind(w->channel); // the file position is shared with the child
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0 && fread(r, sizeof(*r), 1, w->channel) == 1) {
        r->sequence = malloc((r->length + 1) * sizeof(unsigned int));
        if (!r->sequence || fread(r->sequence, sizeof(unsigned int), r->length, w->channel) != r->length) r->status = CRASHED;
    } else r->status = CRASHED;
    fclose(w->channel);
    w->pid = 0;
}

typedef struct {
    const Problem* problem;
    const Options* options;
    const Method* methods;
    Summary* summaries;         // one per method
    double reference;           // cost that gaps refer to; -1 while unknown
    Result best;
} Report;

// Takes the results in task order, however they were computed. Returns 0 if one is wrong.
static int report(Report* rep, const Task* task, Result* r) {
    const Method* m = task->method;
    const Options* o = rep->options;
    unsigned int seed = o->seed + task->run;
    int ok = 1;

    if (r->status == NO_SOLUTION) fprintf(stderr, "%s found no solution.\n", m->id);
    else if (r->status != SOLVED) {
        fprintf(stderr, r->status == CRASHED ? "Error: %s crashed (seed %u).\n" : "Error: %s returned an invalid solution (seed %u).\n", m->id, seed);
        ok = 0;
    } else {
        if (m->isExact && rep->reference < 0.0) rep->reference = r->cost;
        record(&rep->summaries[m - rep->methods], r->cost, r->seconds);
        if (o->csv) { printCsvRow(rep->problem->name, GraphGetNumVertices(rep->problem->g), m->id, task->run, seed, r->cost, rep->reference, r->seconds); fflush(stdout); }
        if (!rep->best.sequence || r->cost < rep->best.cost) { Result previous = rep->best; rep->best = *r; *r = previous; }
    }
    free(r->sequence);
    r->sequence = NULL;
    return ok;
}

static int runTasks(Report* rep, const Task* tasks, unsigned int count) {
    const Options* o = rep->options;
    unsigned int jobs = o->jobs < count ? o->jobs : count;
    int ok = 1;
    if (jobs <= 1) {
        for (unsigned int i = 0; ok && i < count; i++) {
            Result r = solveTask(rep->problem, &tasks[i], o);
            ok = report(rep, &tasks[i], &r);
        }
        return ok;
    }

    Worker* workers = calloc(jobs, sizeof(Worker));
    Result* results = calloc(count, sizeof(Result));
    char* done = calloc(count, 1);
    unsigned int started = 0, running = 0, reported = 0;
    if (!workers || !results || !done) { fprintf(stderr, "Error: out of memory.\n"); ok = 0; }
    while (ok || running > 0) { // after an error, just wait for those still running
        for (unsigned int k = 0; ok && k < jobs && started < count; k++) {
            if (workers[k].pid) continue;
            if (!startWorker(&workers[k], rep->problem, tasks, started, o)) { fprintf(stderr, "Error: cannot start another process.\n"); ok = 0; break; }
            started++; running++;
        }
        if (running == 0) break;
        int status;
        pid_t pid = wait(&status);
        if (pid < 0) { if (errno == EINTR) continue; ok = 0; break; }
        for (unsigned int k = 0; k < jobs; k++) {
            if (workers[k].pid != pid) continue;
            unsigned int index = workers[k].task;
            finishWorker(&workers[k], status, &results[index]);
            done[index] = 1;
            running--;
        }
        while (ok && reported < started && done[reported]) { ok = report(rep, &tasks[reported], &results[reported]); reported++; }
    }
    for (unsigned int i = reported; results && i < count; i++) free(results[i].sequence);
    free(workers); free(results); free(done);
    return ok;
}

// the methods to run on this problem, exact ones first; 0 if there are none
static unsigned int chooseMethods(const Options* o, const Problem* p, Method* methods) {
    if (p->cvrp) {
        methods[0] = (Method){ .id = "savings", .name = "Clarke-Wright Savings" };
        methods[1] = (Method){ .id = "ruin-recreate", .name = "Ruin & Recreate", .isStochastic = 1 };
        return 2;
    }
    int asymmetric = GraphIsDigraph(p->g);
    unsigned int n = GraphGetNumVertices(p->g), count = 0;
    char* selected = calloc(NUM_ALGORITHMS, 1);
    const char* list = o->algorithms ? o->algorithms : asymmetric ? "nn,ils" : "nn,2opt,lk,grasp,ils";
    if (!selected || !selectAlgorithms(list, selected)) { free(selected); return 0; }

    for (unsigned int i = 0; i < NUM_ALGORITHMS; i++) {
        const Algorithm* a = &ALGORITHMS[i];
        if (!selected[i]) continue;
        if (asymmetric && !a->takesDigraphs) { fprintf(stderr, "Skipping %s: it needs a symmetric instance.\n", a->id); continue; }
        if (a->maxVertices && n > a->maxVertices && !o->force) {
            fprintf(stderr, "Skipping %s: %u cities is above its limit of %u (use --force to run it anyway).\n", a->id, n, a->maxVertices);
            continue;
        }
        methods[count++] = (Method){ .id = a->id, .name = a->name, .algorithm = a, .isExact = a->isExact, .isStochastic = a->isStochastic };
    }
    free(selected);
    if (!count) fprintf(stderr, "Error: none of the algorithms can run on this instance.\n");
    return count;
}

static void printRoutes(const CVRPInstance* in, const Result* best) {
    unsigned int routes = 0, load = 0, first = 1;
    for (unsigned int i = 0; i < best->length; i++) routes += best->sequence[i] == in->depot;
    printf("\nBest solution: %.2f with %u routes (capacity %u, depot %u)\n", best->cost, routes, in->capacity, in->depot + 1);
    routes = 0;
    for (unsigned int i = 0; i < best->length; i++) {
        unsigned int c = best->sequence[i];
        if (first) printf("  Route %u:", ++routes);
        first = c == in->depot;
        if (first) { printf("  (load %u)\n", load); load = 0; }
        else { printf(" %u", c + 1); load += in->demand[c]; }
    }
}

static int solve(const Options* o, const Problem* p) {
    Method* methods = calloc(NUM_ALGORITHMS + 2, sizeof(Method));
    Summary* summaries = calloc(NUM_ALGORITHMS + 2, sizeof(Summary));
    unsigned int count = methods && summaries ? chooseMethods(o, p, methods) : 0, numTasks = 0;
    Task* tasks = calloc((size_t)(count + 1) * o->runs, sizeof(Task));
    Report rep = { .problem = p, .options = o, .methods = methods, .summaries = summaries, .reference = o->optimal };
    int ok = count > 0 && tasks;

    for (unsigned int i = 0; ok && i < count; i++) {
        summaries[i].name = methods[i].name;
        for (unsigned int r = 0; r < (methods[i].isStochastic ? o->runs : 1); r++) tasks[numTasks++] = (Task){ &methods[i], r };
    }
    ok = ok && runTasks(&rep, tasks, numTasks);
    if (ok && !o->csv) {
        printSummaries(summaries, count, rep.reference);
        if (p->cvrp && rep.best.sequence) printRoutes(p->cvrp, &rep.best);
    }
    if (ok && o->tourFile && p->cvrp) fprintf(stderr, "Warning: --tour is ignored for a CVRP.\n");
    else if (ok && o->tourFile && rep.best.sequence) ok = writeTour(o->tourFile, p->name, &rep.best);

    free(rep.best.sequence);
    free(tasks); free(methods); free(summaries);
    return ok;
}

int main(int argc, char* argv[]) {
    Options o = { .seed = 1, .runs = 1, .jobs = 1, .optimal = -1.0 };
    enum { OPT_CSV = 256, OPT_FORCE, OPT_TIME };
    static const struct option longOptions[] = {
        {"file", required_argument, NULL, 'f'}, {"random", required_argument, NULL, 'n'}, {"algo", required_argument, NULL, 'a'},
        {"seed", required_argument, NULL, 's'}, {"runs", required_argument, NULL, 'r'}, {"optimal", required_argument, NULL, 'o'},
        {"jobs", required_argument, NULL, 'j'}, {"time", required_argument, NULL, OPT_TIME},
        {"csv", no_argument, NULL, OPT_CSV}, {"tour", required_argument, NULL, 't'}, {"force", no_argument, NULL, OPT_FORCE},
        {"list", no_argument, NULL, 'l'}, {"help", no_argument, NULL, 'h'}, {NULL, 0, NULL, 0}
    };

    int c, ok = 1;
    char* end;
    while (ok && (c = getopt_long(argc, argv, "f:n:a:s:r:j:o:t:lh", longOptions, NULL)) != -1) {
        switch (c) {
            case 'f': o.file = optarg; break;
            case 'n': ok = parseUnsigned(optarg, 3, TSPLIB_MAX_DIMENSION, &o.randomN); break;
            case 'a': o.algorithms = optarg; break;
            case 's': ok = parseUnsigned(optarg, 0, INT_MAX, &o.seed); break;
            case 'r': ok = parseUnsigned(optarg, 1, 100000, &o.runs); break;
            case 'j': ok = parseUnsigned(optarg, 1, 256, &o.jobs); break;
            case OPT_TIME: o.seconds = strtod(optarg, &end); ok = end != optarg && !*end && o.seconds > 0.0 && o.seconds <= 1e6; break;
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
        size_t length = strlen(o.file);
        inst = length > 4 && !strcmp(o.file + length - 4, ".txt") ? SolomonRead(o.file) : TSPLIBRead(o.file);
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

    CVRPInstance cvrp = { 0 };
    if (inst && inst->demand)
        cvrp = (CVRPInstance){ inst->graph->g, inst->demand, inst->capacity, inst->depot, inst->ready, inst->due, inst->service };
    Problem problem = { .name = name, .g = inst ? inst->graph->g : random->g, .cvrp = cvrp.g ? &cvrp : NULL };
    ok = solve(&o, &problem);

    TSPLIBDestroy(&inst);
    NamedGraphDestroy(&random);
    return ok ? 0 : 1;
}
