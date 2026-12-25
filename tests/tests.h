// tests.h - what the test files share: the CHECK macro, random graphs, and the list of groups.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// Mostly properties that must hold on ANY instance (exact methods agree, bounds <= optimum <= heuristics, tracked cost == recomputed cost), checked on fixed-seed random graphs, plus published TSPLIB / CVRPLIB optima.
// To add a group: write void testSomething(void) in a tests/test_*.c file, declare it below, and add it to run_tests.c and to TEST_GROUPS in the Makefile.

#ifndef _TESTS_H_
#define _TESTS_H_

#include "../TravelingSalesmanProblem.h"
#include "../headers/AlgorithmRegistry.h"
#include "../headers/TSPLIB.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int checks, failures;

// Counts a check; if it fails, says where and prints the message (a printf format and its arguments), and goes on.
#define CHECK(cond, ...) do { \
        checks++; \
        if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s -- ", __FILE__, __LINE__, #cond); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } \
    } while (0)

int near(double a, double b); // equal but for rounding

typedef enum { EUCLIDEAN_INT, EUCLIDEAN_REAL, NON_METRIC, SPARSE, NUM_KINDS } Kind;
extern const char* const KIND_NAMES[];

Graph* randomGraph(unsigned int n, Kind kind, unsigned int seed); // leaves rand() seeded

// Runs an algorithm of the registry, checks its tour, and returns the cost (-1 if it found none). `what` describes the graph, for the messages.
double solve(const char* id, const Graph* g, const char* what);

TSPLIBInstance* load(const char* name); // a file of instances/

// Groups
void testStructures(void);
void testGraphs(void);
void testParser(void);
void testExact(void);
void testHeuristics(void);
void testRobustness(void);
void testILS(void);
void testCVRP(void);
void testVRPTW(void);
void testATSP(void);
void testCli(void);

#endif // _TESTS_H_
