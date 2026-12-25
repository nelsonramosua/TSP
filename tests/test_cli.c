// test_cli.c - the command line tool, run as a user would.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "tests.h"
#include "../headers/Timer.h"
#include <sys/wait.h>

// runs the command line tool; returns its exit status and captures stdout
static int runCli(const char* args, char* out, size_t size) {
    const char* binary = getenv("TSP_BIN");
    char command[512];
    snprintf(command, sizeof(command), "%s %s 2>/dev/null", binary ? binary : "./TSP", args);
    FILE* p = popen(command, "r");
    if (!p) return -1;
    size_t len = fread(out, 1, size - 1, p);
    out[len] = '\0';
    int status = pclose(p);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

void testCli(void) {
    char out[8192], again[8192];
    // 2opt prints progress to stdout, which must not leak into the CSV
    CHECK(runCli("-f instances/gr17.tsp -a 2opt,ils,bnb-1tree -r 3 -s 5 --csv", out, sizeof(out)) == 0, "csv run");
    unsigned int lines = 0;
    for (const char* c = out; *c; c++) lines += *c == '\n';
    CHECK(lines == 1 + 1 + 1 + 3, "%u lines:\n%s", lines, out);
    CHECK(!strncmp(out, "instance,n,algorithm,run,seed,cost,gap_percent,seconds\ngr17,17,bnb-1tree,0,5,2085.000000,0.000,", 95), "%s", out);
    CHECK(strstr(out, "gr17,17,ils,2,7,") != NULL, "%s", out);

    // same seed: same everything but the time, which is the last column
    CHECK(runCli("-n 60 -a sa,grasp,ils -s 3 --csv", out, sizeof(out)) == 0 && runCli("-n 60 -a sa,grasp,ils -s 3 --csv", again, sizeof(again)) == 0, "random run");
    char* saveA;
    char* saveB;
    strtok_r(out, "\n", &saveA); // skip the header
    strtok_r(again, "\n", &saveB);
    // cppcheck-suppress constVariablePointer
    char* a = strtok_r(NULL, "\n", &saveA);
    // cppcheck-suppress constVariablePointer
    char* b = strtok_r(NULL, "\n", &saveB);
    unsigned int rows = 0;
    for (; a && b; a = strtok_r(NULL, "\n", &saveA), b = strtok_r(NULL, "\n", &saveB), rows++) {
        *strrchr(a, ',') = '\0'; *strrchr(b, ',') = '\0';
        CHECK(!strcmp(a, b), "'%s' vs '%s'", a, b);
    }
    CHECK(rows == 3, "%u rows", rows);

    // the same rows in the same order, however many processes compute them
    const char* const serial = "-n 40 -a nn,grasp,ils,bnb-1tree -r 4 --csv | cut -d, -f1-7";
    CHECK(runCli(serial, out, sizeof(out)) == 0 && runCli("-j 3 -n 40 -a nn,grasp,ils,bnb-1tree -r 4 --csv | cut -d, -f1-7", again, sizeof(again)) == 0 && !strcmp(out, again), "parallel:\n%s\n%s", out, again);
    CHECK(strstr(out, ",ils,3,4,") != NULL, "%s", out);

    double start = TimerNow();
    CHECK(runCli("-n 50 -a grasp,ils --time 0.5 -j 2 --csv", out, sizeof(out)) == 0, "time limit");
    double elapsed = TimerNow() - start;
    CHECK(elapsed > 0.4 && elapsed < 5.0, "took %f s", elapsed);

    CHECK(runCli("-f instances/br17.atsp -a all --csv", out, sizeof(out)) == 0 && strstr(out, "br17,17,held-karp,0,1,39.000000,0.000,") && strstr(out, "br17,17,ils,0,1,39.000000,0.000,"), "%s", out);
    CHECK(runCli("-f instances/br17.atsp -a 2opt", out, sizeof(out)) == 1, "2-Opt on an ATSP");
    CHECK(runCli("-f instances/C101.txt -o 828.94 --time 1", out, sizeof(out)) == 0 && strstr(out, "Best solution: 828.94 with 10 routes"), "%s", out);

    CHECK(runCli("-f instances/E-n22-k4.vrp -o 375", out, sizeof(out)) == 0 && strstr(out, "Best solution: 375.00 with 4 routes"), "%s", out);
    CHECK(runCli("--help", out, sizeof(out)) == 0 && runCli("--list", out, sizeof(out)) == 0, "help");

    static const char* const bad[] = { "", "-n 2", "-n x", "-n 10 -f instances/gr17.tsp", "-n 10 -a nope", "-n 10 -r 0", "-n 10 -s -1", "-n 10 -o 0", "-n 10 -j 0", "-n 10 --time 0", "-n 10 --time x", "-n 10 extra", "-f nope.tsp", "-f README.md" };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        int status = runCli(bad[i], out, sizeof(out));
        CHECK(status == 1 || status == 2, "'%s' exited with %d", bad[i], status);
    }
}
