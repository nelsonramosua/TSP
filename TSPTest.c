// TSPTest.c - Tests different versions of TSP algorithms with NamedGraph.
//
// Nelson Ramos, 124921.
//
// November, 2025.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#include "TravelingSalesmanProblem.h"
#include "headers/GraphFactory.h"
#include "headers/TSPTest.h"
#include "headers/Timer.h"

// cppcheck-suppress constParameter
int main(int argc, char* argv[]) {
    // ./TSP_COMPARISON [count] [seed]: the seed is printed, so that any run can be repeated.
    unsigned int seed = argc > 2 ? (unsigned int)strtoul(argv[2], NULL, 10) : (unsigned int)time(NULL);
    srand(seed);
    printf("Seed: %u\n", seed);

    GraphTestCase tests[] = {
        {CreateGraphAula, "Graph Aula", -1},
        {CreateTriangleGraph3, "Triangle (3 nodes)", -1},          // smallest TSP: one tour
        {CreateSquareGraph4, "Square w/ diagonals (4 nodes)", -1}, // smallest with a real 2-Opt choice
        {CreateAveiroCitiesGraph, "Aveiro District Cities", -1},
        {CreatePortugal12CitiesGraph, "Graph 12 Portuguese Cities", -1},
        {CreateEurope12CitiesGraph, "Graph 12 European Cities", -1},
        {CreateMatrixGraph15, "Matrix Graph 15 Nodes", -1},
        {CreateMatrixGraph20, "Matrix Graph 20 Nodes", -1},
        {CreateEuclideanGraph15, "Euclidean Graph 15 Nodes", -1},
        {CreateNonMetricGraph8, "Non-Metric Graph 8 Nodes", -1}, // triangle inequality violated (HK still exact)
        {CreateEil51Graph, "TSPLIB - Eil51", 426},
        {CreateOliver30Graph, "TSPLIB - Oliver30", 420},
        {CreateSwiss42Graph, "TSPLIB - Swiss42", 1273},
        {CreateBays29Graph, "TSPLIB - Bays29", 2020},
        {CreateKroA100Graph, "TSPLIB - kroA100", 21282},
        {CreateA280Graph, "TSPLIB - A280", 2579} // largest instance; the cubic methods (3-Opt/Tabu/ACO) are gated off for it.
    };
    // Add your own! (Add in GraphFactory.c/.h (prototype!) and call here!). See GraphFactory.c for more info.

    int numTests = sizeof(tests) / sizeof(tests[0]); int count = numTests;
    if (argc > 1) {
        int arg = atoi(argv[1]);
        if (arg > 0 && arg <= numTests) count = arg;
        else printf("Invalid count or count exceeds available tests. Running all %d tests.\n", numTests);
    }

    printf("Running %d graph test(s)...\n", count);
    for (int i = 0; i < count; i++) testRunNamedGraph(tests[i]);

    printf("All graphs tested.\n");
    return 0;
}

// helper: creates, tests, and destroys a NamedGraph
static void testRunNamedGraph(GraphTestCase testCase) {
    NamedGraph* namedGraph = testCase.graphCreator();

    if (!namedGraph) return;
    if (!namedGraph->g) { NamedGraphDestroy(&namedGraph); return; }

    unsigned int numVertices = GraphGetNumVertices(namedGraph->g);
    double actualBestCost = testCase.optimal;
    Tour* heldKarpTour = NULL;

    if (numVertices <= 20 && testCase.optimal == -1) {
        heldKarpTour = HeldKarp_FindTour(namedGraph->g);
        if (heldKarpTour) {
            TourMapCityNames(heldKarpTour, namedGraph);
            TourInvariant(heldKarpTour, numVertices);
            actualBestCost = heldKarpTour->cost;
        }
    }

    runTSPAlgorithms(namedGraph, testCase.name, actualBestCost, heldKarpTour);

    if (heldKarpTour) TourDestroy(&heldKarpTour);
    NamedGraphDestroy(&namedGraph);
}

static void runTSPAlgorithms(NamedGraph* namedGraph, const char* graphName, double actualCost, const Tour* heldKarpTour) {
    if (!namedGraph) return;

    printf("\n\n\t\tTESTING GRAPH: %s\n", graphName);

    const Graph* g = namedGraph->g;
    unsigned int numVertices = GraphGetNumVertices(g);

    Tour* nearestNeighbourTour = NULL;

    // Lower Bound (MST)
    double lowerBoundMST = LowerBound_MST(g);
    double lowerBoundHKLR = LowerBound_HeldKarp(g);
    printf("\t**LOWER BOUNDS: %.2f (MST) | %.2f (HKLR)**\n", lowerBoundMST, lowerBoundHKLR);
    if (actualCost != -1) printf("\t     Actual Best Cost: %.2f (%s)\n", actualCost, numVertices > 20 ? "by TSPLIB" : "by HK DP");

    // 0. Brute-Force (only for GraphGetNumVertices(ng->g) <= 10)
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = ExhaustiveSearch_Adapter, .name = "Brute-Force", .maxVertices = 10, .extra = NULL });

    // 0.5. Brute-Force w/ Pruning (only for GraphGetNumVertices(ng->g) <= 12)
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = ExhaustiveSearchPruning_Adapter, .name = "Brute-Force w/ Pruning", .maxVertices = 12, .extra = NULL });

    // 0.7. Branch & Bound (exact; lower-bound pruning). Gated small — worst case still exponential.
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = BranchAndBound_Adapter, .name = "Branch & Bound", .maxVertices = 15, .extra = NULL });

    // 0.8. Branch & Bound on 1-tree bounds (exact)
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = BranchAndBoundOneTree_Adapter, .name = "Branch & Bound (1-tree)", .maxVertices = 70, .extra = NULL });

    // 0.9. Branch & Cut (exact)
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = BranchAndCut_Adapter, .name = "Branch & Cut", .maxVertices = 100, .extra = NULL });

    // 1. Held-Karp (only for GraphGetNumVertices(ng->g) <= 20)
    printf("\n[Held-Karp]\n");
    if (heldKarpTour) TourDisplay(heldKarpTour);
    else printf("Disabled because graph has too many vertices (%u > 20) and it would be too slow.\n", numVertices);

    // 2. Nearest Neighbour (called directly to keep nearestNeighbourTour)
    printf("\n[Nearest Neighbour Heuristic]\n");
    nearestNeighbourTour = NearestNeighbour_FindTour(g, 0);
    if (nearestNeighbourTour) {
        TourMapCityNames(nearestNeighbourTour, namedGraph);
        TourInvariant(nearestNeighbourTour, numVertices);
        TourDisplay(nearestNeighbourTour);
    }

    // 3. 2-Opt Improvement (based on Nearest Neighbour)
    if (nearestNeighbourTour) {
        Tour * twoOptTour = TourDeepCopy(nearestNeighbourTour);
        executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
            .tspFun = TwoOpt_Adapter, .name = "2-Opt Improvement", .maxVertices = 0, .extra = twoOptTour });

        // 3.1. Or-Opt Improvement (based on Nearest Neighbour)
        Tour* orOptTour = TourDeepCopy(nearestNeighbourTour);
        executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
            .tspFun = OrOpt_Adapter, .name = "Or-Opt Improvement", .maxVertices = 0, .extra = orOptTour });

        // 3.2. 3-Opt Improvement (based on Nearest Neighbour)
        // gated (cubic per pass): only copy the seed when it will actually run, else executeDisplay leaks it
        Tour* threeOptTour = (numVertices <= 100) ? TourDeepCopy(nearestNeighbourTour) : NULL;
        executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
            .tspFun = ThreeOpt_Adapter, .name = "3-Opt Improvement", .maxVertices = 100, .extra = threeOptTour });

        // 3.3. Lin-Kernighan Improvement (based on Nearest Neighbour)
        Tour* lkTour = TourDeepCopy(nearestNeighbourTour);
        executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
            .tspFun = LinKernighan_Adapter, .name = "Lin-Kernighan Improvement", .maxVertices = 0, .extra = lkTour });
    }

    // 4. Greedy
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = Greedy_Adapter, .name = "Greedy Heuristic", .maxVertices = 0, .extra = NULL });

    // 5. Nearest Insertion
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = NearestInsertion_Adapter, .name = "Nearest Insertion Heuristic", .maxVertices = 0, .extra = NULL });

    // 5.1. Farthest Insertion
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = FarthestInsertion_Adapter, .name = "Farthest Insertion Heuristic", .maxVertices = 0, .extra = NULL });

    // 5.2. Clarke-Wright Savings
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = ClarkeWright_Adapter, .name = "Clarke-Wright Savings Heuristic", .maxVertices = 0, .extra = NULL });

    // 6. Christofides
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = Christofides_Adapter, .name = "Christofides Algorithm", .maxVertices = 0, .extra = NULL });

    // 7. Simulated Annealing (based on Nearest Neighbour)
    if (nearestNeighbourTour) {
        unsigned int* initialTour = malloc((numVertices + 1) * sizeof(unsigned int));
        if (initialTour) {
            memcpy(initialTour, nearestNeighbourTour->path, (numVertices + 1) * sizeof(unsigned int));
            executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
                    .tspFun = SimAnnealing_Adapter, .name = "Simulated Annealing", .maxVertices = 0, .extra = initialTour });
            free(initialTour);
        }
    }
    TourDestroy(&nearestNeighbourTour); // destroy previously left nearestNeighbourTour.

    // 8. Ant Colony
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = AntColony_Adapter, .name = "Ant Colony Optimization", .maxVertices = 60, .extra = NULL });

    // 8.5. Tabu Search
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = TabuSearch_Adapter, .name = "Tabu Search", .maxVertices = 100, .extra = NULL });

    // 8.7. GRASP (randomized-greedy construction + 2-Opt, multi-start)
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = GRASP_Adapter, .name = "GRASP", .maxVertices = 0, .extra = NULL });

    // 8.8. ISPO (discrete PSO with mobile operators + SA neighbourhood)
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = ISPO_Adapter, .name = "ISPO", .maxVertices = 100, .extra = NULL });

    // 8.9. Iterated Local Search (2-Opt + Or-Opt, kicked by segment exchanges)
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = IteratedLocalSearch_Adapter, .name = "Iterated Local Search", .maxVertices = 0, .extra = NULL });

    // 9. Genetic Algorithm
    executeDisplay(namedGraph, numVertices, (TSPAlgorithm){
        .tspFun = GeneticAlgorithm_Adapter, .name = "Genetic Algorithm Optimization", .maxVertices = 100, .extra = NULL });

    printf("TESTING COMPLETE: %s\n", graphName);
}

// helper: runs and displays a Tour using the context provided by the ADT
static void executeDisplay(NamedGraph* namedGraph, unsigned int numVertices, TSPAlgorithm algorithm) {
    printf("\n[%s]\n", algorithm.name);

    if (algorithm.maxVertices > 0 && numVertices > algorithm.maxVertices) {
        printf("Disabled because graph has too many vertices (%u > %u) and it would be too slow.\n", numVertices, algorithm.maxVertices);
        return;
    }

    double start = TimerNow();
    Tour* tour = algorithm.tspFun(namedGraph->g, algorithm.extra);
    double seconds = TimerNow() - start;
    if (!tour) return;

    TourMapCityNames(tour, namedGraph);
    TourInvariant(tour, numVertices);
    TourDisplay(tour);
    printf("  Time: %.4f s\n", seconds);
    TourDestroy(&tour);
}