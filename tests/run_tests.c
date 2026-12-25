// run_tests.c - runs one group of automated tests.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// Usage: run_tests <group>; `make -j test` runs every group. The tests are in the test_*.c files.
// Algorithms print progress to stdout, which is silenced here; test reports go to stderr.

#include "tests.h"

static const struct { const char* name; void (*run)(void); } GROUPS[] = {
    {"structures", testStructures}, {"graphs", testGraphs}, {"parser", testParser}, {"exact", testExact},
    {"heuristics", testHeuristics}, {"robustness", testRobustness}, {"ils", testILS}, {"cvrp", testCVRP},
    {"vrptw", testVRPTW}, {"atsp", testATSP}, {"cli", testCli}
};
static const size_t NUM_GROUPS = sizeof(GROUPS) / sizeof(GROUPS[0]);

// cppcheck-suppress constParameter
int main(int argc, char* argv[]) {
    for (size_t i = 0; argc == 2 && i < NUM_GROUPS; i++) {
        if (strcmp(GROUPS[i].name, argv[1]) != 0) continue;
        if (!freopen("/dev/null", "w", stdout)) return 2;
        GROUPS[i].run();
        fprintf(stderr, "%-11s %5d checks, %d failed\n", argv[1], checks, failures);
        return failures ? 1 : 0;
    }
    fprintf(stderr, "usage: %s GROUP   groups:", argv[0]);
    for (size_t i = 0; i < NUM_GROUPS; i++) fprintf(stderr, " %s", GROUPS[i].name);
    fputc('\n', stderr);
    return 2;
}
