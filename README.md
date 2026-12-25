# Traveling Salesman Problem (TSP) Solver

[![Language](https://img.shields.io/badge/language-C-blue.svg)](https://devdocs.io/c/)
[![License](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)
[![Year](https://img.shields.io/badge/year-2025--2026-orange.svg)](CHANGELOG.md)
[![Release](https://img.shields.io/github/v/release/nelsonramosua/TSP)](https://github.com/nelsonramosua/TSP/releases/latest)
[![CI Status](https://github.com/nelsonramosua/TSP/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/nelsonramosua/TSP/actions/workflows/ci.yml)

This repository implements multiple algorithms to solve the **Traveling Salesman Problem (TSP)**, including exact methods, heuristics, and meta-heuristics. It aims to compare the (best) Tours (paths, if you want) found by each.

For purposes of this project, I chose to reuse the Graph implementation by AED Professors at Universidade de Aveiro: Dr. Joaquim Madeira, Dr. João Manuel Rodrigues & Dr. Tomás Oliveira e Silva, which also uses a Sorted List implemented by them. It would, in fact, have been better to create a new ADT, but for time reasons, I reused that one.

I do not deserve (full) credit for this project. I based my implementations on resources available on the internet (research papers, youtube videos, blog posts, etc.); furthermore, I had some AI assistance (Claude Opus 4.5) for some of the implementations, which proved, nevertheless, to be a futile exercise, as in a project of this dimension, it was inconsistent and produced a lot of garbage code. \
I must also admit that some of these are mere transcriptions of code available online (mostly C++ code) – namely, Held-Karp Lower Bound with Lagrangian relaxation, and Held-Karp DP Exact algorithm; also, Christofides (which uses the Blossom Algorithm, «transcribed» from C++). Thus, I do not take credit for those implementations. They were added here only for comparison purposes.

This project was done for academic, experimentation and fun purposes, and thus should not be taken seriously into a production environment.

---

## Key Features

- **23 Algorithms** - From brute-force and Branch & Cut to Lin-Kernighan, Iterated Local Search, Tabu Search, GRASP, ISPO and the genetic algorithm.
- **[Interactive web demo](https://nelsonramosua.github.io/TSP/demo/)** - Watch the C code solve tours and deliveries in the browser (WebAssembly), on an open map or on real roads, from one Portuguese municipality to all of Europe.
- **Command Line Tool** - Runs any algorithm on any TSPLIB file, with seeds, repeated runs, statistics and CSV output.
- **Asymmetric TSP (ATSP)** - When there and back do not cost the same.
- **Vehicle Routing (CVRP, VRPTW)** - Several vehicles with limited capacity, and optionally time windows.
- **Automated Tests** - Cross-checks between exact methods, bounds and heuristics.
- **[Nightly Benchmarks](https://nelsonramosua.github.io/TSP/benchmarks/)** - Quality and time of every algorithm on TSPLIB instances, and a warning when one gets worse.
- **Real-world Graphs** - Portuguese and European cities.
- **Named Vertices** - City names support.
- **Lower Bounds** - MST and Held-Karp estimates.
- **Comparison Mode** - Side-by-side analysis.
- **Graph Export** - DOT format.
- **Memory Safety** - Valgrind-tested, and the file readers are fuzzed.

---

## System Overview

![System Overview](https://raw.githubusercontent.com/nelsonramosua/TSP/main/docs/systemOverview.png)

---

## Project Structure

```
TSP/
├── TravelingSalesmanProblem.h  # Main project header: the graph and every algorithm
├── TSPTest.c                   # Comparison driver (TSP_COMPARISON)
├── TSP.c                       # Command line tool (TSP)
├── AlgorithmRegistry.c         # Every TSP algorithm behind one signature: for the driver, the tool, the tests and the demo
├── GraphFactory.c              # Predefined and random graphs
├── Tour.c                      # Tour ADT
├── headers/                    # One header per module, plus:
│   ├── Metaheuristics.h        # Parameters of the meta-heuristics
│   ├── OneTree.h               # What Branch & Cut borrows from Branch & Bound (1-tree)
│   └── Timer.h                 # Wall clock
├── implementations/
│   ├── exact/
│   │   ├── ExhaustiveSearch.c
│   │   ├── ExhaustiveSearchPruning.c
│   │   ├── BranchAndBound.c
│   │   ├── BranchAndBoundOneTree.c  # Branch & Bound on Held-Karp 1-tree bounds
│   │   ├── BranchAndCut.c      # Linear programming with cutting planes
│   │   ├── LinearProgram.c     # Dual simplex, written for Branch & Cut
│   │   └── HeldKarp.c
│   ├── heuristics/
│   │   ├── NearestNeighbour.c
│   │   ├── Greedy.c
│   │   ├── NearestInsertion.c
│   │   ├── FarthestInsertion.c
│   │   ├── ClarkeWright.c      # Savings construction heuristic
│   │   ├── Christofides.c
│   │   └── blossom/            # Blossom algorithm for minimum weight perfect matching, and its wrapper
│   ├── metaheuristics/
│   │   ├── TwoOpt.c
│   │   ├── OrOpt.c
│   │   ├── ThreeOpt.c
│   │   ├── LocalSearch.c       # Lin-Kernighan + Or-Opt engine shared by LK, ILS, GRASP, ISPO and GA
│   │   ├── LinKernighan.c
│   │   ├── IteratedLocalSearch.c   # LocalSearch, kicked by segment exchanges
│   │   ├── SimulatedAnnealing.c
│   │   ├── TabuSearch.c
│   │   ├── GRASP.c
│   │   ├── AntColony.c
│   │   ├── GeneticAlgorithm.c
│   │   └── ISPO.c              # Discrete PSO (mobile operators) + memetic local search
│   ├── atsp/ATSP.c             # Asymmetric TSP
│   ├── vrp/CVRP.c              # Vehicle routing, with optional time windows
│   ├── lowerBounds/            # LowerBound_MST.c, LowerBound_HeldKarp.c
│   ├── mst/Prim_MST.c          # Minimum spanning tree (used by Christofides.c and LowerBound_MST.c)
│   └── graph/
│       ├── Graph.c             # Graph ADT, by the AED professors
│       ├── SortedList.c        # Used by Graph.c, also theirs
│       ├── NamedGraph.c        # Graph whose vertices have names
│       ├── HashMap.c           # Simple map (vertexId, cityName), for NamedGraph
│       ├── PriorityQueue.c     # Indexed min-heap (used by Greedy and NeighbourList)
│       ├── NeighbourList.c     # k-nearest-neighbour candidate lists
│       ├── DistanceMatrix.c    # Dense N*N edge-weight cache for O(1) lookups
│       ├── TSPLIB.c            # Reads TSPLIB (.tsp / .atsp / .vrp) and Solomon (.txt) files
│       └── Trace.c             # Optional hook that reports each step, for the GIFs and the demo
├── tests/
│   ├── run_tests.c             # Automated tests (make test): runs one group
│   ├── test_*.c                # The tests, by area: structures, graphs, parser, exact, heuristics, local_search, routing, atsp, cli
│   ├── tests.h, common.c       # What they share
│   ├── fuzz_readers.c          # Fuzzer of the file readers (make fuzz)
│   └── fuzz/                   # The files it starts from
├── instances/                  # TSPLIB / CVRPLIB / Solomon files
├── graphs/                     # Predefined and generated graphs (.dot)
├── web/tsp_wasm.c              # Web demo: its C interface
├── docs/
│   ├── ARCHITECTURE.md         # The diagrams below, in mermaid
│   ├── demo/                   # Web demo: page, and maps with roads
│   └── benchmarks/             # Page with the nightly benchmark
├── tools/
│   ├── benchmark.py            # Runs the benchmark, and finds what got worse
│   ├── plot_results.py         # Plots the CSV of the command line tool
│   ├── make_demo_maps.py       # Makes the demo's maps
│   ├── make_diagrams.py        # Draws the diagrams (make diagrams)
│   └── make_gifs.sh            # Makes the animations (make gifs), with animate.c and render_gif.py
├── builds/                     # Build objects, when you run make
├── Makefile
├── Dockerfile
└── LICENSE
```

**Note**: ISPO (from this paper: https://www.researchgate.net/publication/271285365_ISPO_A_New_Way_to_Solve_Traveling_Salesman_Problem) is now implemented in `implementations/metaheuristics/ISPO.c`.
Despite the name, it is a *discrete* PSO: the velocity is a "mobile sequence" of "mobile operators" (each moves a city some steps along the tour), and it is hybridised with a local search. 
Here, that local search is a Lin-Kernighan + Or-Opt descent applied to every particle, which is what makes it competitive (near-optimal on the tested instances).

### Module Dependencies

![Module Dependencies](https://raw.githubusercontent.com/nelsonramosua/TSP/main/docs/moduleDependencies.png)

--- 

## Data Flow

![Data Flow](https://raw.githubusercontent.com/nelsonramosua/TSP/main/docs/dataFlowDiagram.png)

---

## Motivation

This project explores the tradeoffs between exact, heuristic and metaheuristic approaches to the Traveling Salesman Problem, focusing on:

- solution quality vs runtime.
- practical performance on small vs medium graphs.
- to some degree, C best practices and scalability.

---

## Algorithm Animations

Each animation shows the algorithm running on **TSPLIB Eil51** (51 cities). 
They are produced by an optional, zero-overhead trace hook (`headers/Trace.h`) that is inert in normal runs; regenerate them with **`make gifs`** (needs `python3` + `matplotlib` + `Pillow`). 
See [`tools/`](tools/).

<table>
<tr>
<td align="center"><img src="https://raw.githubusercontent.com/nelsonramosua/TSP/main/docs/gifs/nn.gif" width="240"><br><sub><b>Nearest Neighbour</b><br>greedy walk; last edges forced long</sub></td>
<td align="center"><img src="https://raw.githubusercontent.com/nelsonramosua/TSP/main/docs/gifs/farthest.gif" width="240"><br><sub><b>Farthest Insertion</b><br>outliers first sketch the outline</sub></td>
<td align="center"><img src="https://raw.githubusercontent.com/nelsonramosua/TSP/main/docs/gifs/christofides.gif" width="240"><br><sub><b>Christofides</b><br>Euler tour shortcut into a cycle</sub></td>
</tr>
<tr>
<td align="center"><img src="https://raw.githubusercontent.com/nelsonramosua/TSP/main/docs/gifs/2opt.gif" width="240"><br><sub><b>2-Opt</b><br>each move uncrosses two edges</sub></td>
<td align="center"><img src="https://raw.githubusercontent.com/nelsonramosua/TSP/main/docs/gifs/lk.gif" width="240"><br><sub><b>Lin-Kernighan</b><br>variable-depth edge exchanges</sub></td>
<td align="center"><sub>Or-Opt and 3-Opt animate almost identically to 2-Opt (edges uncrossing), so only 2-Opt and the stronger Lin-Kernighan are shown.</sub></td>
</tr>
<tr>
<td align="center"><img src="https://raw.githubusercontent.com/nelsonramosua/TSP/main/docs/gifs/sa.gif" width="240"><br><sub><b>Simulated Annealing</b><br>jitter that cools into a tour</sub></td>
<td align="center"><img src="https://raw.githubusercontent.com/nelsonramosua/TSP/main/docs/gifs/aco.gif" width="240"><br><sub><b>Ant Colony</b><br>best-so-far as pheromone builds</sub></td>
<td align="center"><img src="https://raw.githubusercontent.com/nelsonramosua/TSP/main/docs/gifs/ga.gif" width="240"><br><sub><b>Genetic Algorithm</b><br>best-so-far across generations</sub></td>
</tr>
<tr>
<td align="center"><img src="https://raw.githubusercontent.com/nelsonramosua/TSP/main/docs/gifs/grasp.gif" width="240"><br><sub><b>GRASP</b><br>each restart's local optimum</sub></td>
<td colspan="2" align="center"><sub>Frames are emitted at each algorithm's natural step (a city added, a move applied, a new best); the title shows the current tour cost.</sub></td>
</tr>
</table>

---

## Metaheuristic Algorithms

The macro configurations for the metaheuristic algorithms can be tuned in headers/Metaheuristics.h.

---

## Implemented Algorithms

| Algorithm                 | Type            | Time Complexity (worst case)                | Notes                                                                 |
| :------------------------ | :-------------: | :------------------------------------: | :------------------------------------------------------------------- |
| **Exhaustive Search**     | Exact           | $O(N!)$                                | Finds the optimal solution; infeasible for $N \ge 12$.              |
| **Exhaustive Search with Pruning** | Exact           | $O(N!)$                                | Optimized exhaustive search that prunes branches based on cost bounds. Still infeasible for $N \ge 12$.|
| **Branch & Bound**        | Exact           | $O(N!)$ worst case                     | Exact DFS with an admissible lower bound (min-edge sum) + Nearest-Neighbour incumbent + nearest-first ordering; prunes hard, but still exponential (gated to small $N$). |
| **Branch & Bound (1-tree)** | Exact         | exponential worst case, $O(N^2)$ per bound | Bounds each node with a minimum 1-tree tightened by subgradient ascent (Held & Karp). Proves the optimum of random instances with 70 cities in a fraction of a second; hard ones can still take very long (e.g. TSPLIB pr76, over a minute). Edges that no better tour can use, or do without, are fixed by their reduced cost. |
| **Branch & Cut** | Exact | exponential worst case | Solves the linear relaxation with its own simplex, and tightens it with cutting planes (subtour, blossom and comb inequalities) before branching. Most random instances with 100 cities take 1 to 3 seconds; pr76 takes about 15 s, and A280 (above its default limit of 100) about one. |
| **Held-Karp Algorithm**            | Exact           | $O(N^2 \times 2^N)$                    | Dynamic programming approach; finds the optimal solution for small graphs. Too slow for $N \ge 20$.|
| **Nearest Neighbour**      | Heuristic       | $O(N^2)$                               | Fast, but solution quality may vary; starting point affects the tour. |
| **Greedy Heuristic**      | Heuristic       | $O(N^2 \times \log N)$                        | Cheapest-insertion construction; each step inserts the vertex with the cheapest insertion cost (kept in a min-heap -- see `PriorityQueue.h`). |
| **Nearest Insertion** | Heuristic | $O(N^3)$ | Constructive method: selects the unvisited node closest to any edge in the current partial tour. |
| **Farthest Insertion** | Heuristic | $O(N^3)$ | Constructive; inserts the node *farthest* from the current tour (cheapest position). Usually beats Nearest Insertion. |
| **Clarke-Wright Savings** | Heuristic | $O(N^2 \times \log N)$ | Constructive; merges chains by decreasing "savings" $d(0,i)+d(0,j)-d(i,j)$ around a depot. |
| **Christofides Algorithm**| Heuristic       | $O(N^3)$                               | Guarantees a tour $\le 1.5\times$ optimal for metric TSP. Uses Blossom algorithm. |
| **2-Opt Improvement**     | Meta-heuristic  | $O(N \times k)$ per pass | Local search to improve an existing tour; often used after other algorithms. Uses $k$-nearest candidate lists (for $N \le k+1$ this is a full 2-Opt), so it scales to large instances. |
| **Or-Opt Improvement**    | Meta-heuristic  | $O(N \times k)$ per pass | Local search that relocates chains of 1–3 cities (optionally reversed); complements 2-Opt. Candidate-list restricted, like 2-Opt. |
| **3-Opt Improvement**     | Meta-heuristic  | $O(N^3)$      | Local search removing 3 edges and trying all 7 reconnections; stronger neighbourhood than 2-Opt. |
| **Lin-Kernighan**         | Meta-heuristic  | $O(N)$ per move at worst | Variable-depth local search: chains of moves that exchange up to five edges each, with several alternatives at each level, plus Or-Opt moves. Uses candidate lists and a work queue, so only cities near a change are looked at again. The strongest local search here, and the engine of the methods below. |
| **Simulated Annealing**   | Meta-heuristic  | $O(N^2 \times \text{Iterations}) = O(N^3 \times \text{SA-MULTIPLIER})$      | Probabilistic improvement using 2-opt swaps. |
| **Ant Colony Optimization** | Meta-heuristic | $O(N^2 \times \text{Iterations} \times \text{Ants}) = O(N^3 \times \text{Iterations})$ | Probabilistic search guided by pheromone trails; computationally heavier but can yield high-quality solutions. |
| **Genetic Algorithm (GA)** | Meta-heuristic | $O(N^2 \times \text{Generations} \times \text{Population})$ | Population-based search simulating evolution (selection, crossover, mutation). Depending on the # Generations, it can be very slow. For the current parameters, that's for around $N \ge 55$.|
| **Tabu Search** | Meta-heuristic | $O(N^2 \times \text{Iterations}) = O(N^3 \times \text{TABU-MULTIPLIER})$ | Best-improvement 2-Opt search with a tabu list (recently-added edges are protected) plus an aspiration criterion; accepts worsening moves to escape local optima. |
| **GRASP** | Meta-heuristic | $O(\text{Iterations} \times (N^2 + \text{descent}))$ | Multi-start: each restart builds a randomized-greedy tour (restricted-candidate-list nearest neighbour) then improves it with Lin-Kernighan; keeps the best. Reaches the optimum on several instances (e.g. Swiss42, Bays29). |
| **Iterated Local Search** | Meta-heuristic | $O(N)$ per kick, $N \times \text{ILS-MULTIPLIER}$ kicks | Keeps one tour and repeats: local segment-exchange kick, Lin-Kernighan + Or-Opt descent around the kick only, roll back if worse. The best heuristic here (finds the optimum of A280; averages under 0.2% over it on pcb442). |
| **ISPO** | Meta-heuristic | $O(\text{Particles} \times \text{Iterations} \times N^2)$ | Discrete PSO whose velocity is a "mobile sequence" of move-a-city-*k*-steps operators (Wang, Mu & Zhu 2013), hybridised with a memetic local search descent on every particle. Optimal on the tested instances of up to 100 cities, but slow. |
| **Lower Bound MST**     | Utility         | $O(N^2)$                          | Provides a minimum cost estimate using a **Minimum Spanning Tree**. |
| **Lower Bound Held-Karp Lagrangian Relaxation**     | Utility         | $O(N^2)$ per iteration                          | Provides a minimum cost estimate using a **Held-Karp Lagrangian Relaxation**. |

**Notes**: 
Time complexity does not tell the whole story... even more so for small $N$ (numVertices). 
Meta-heuristic algorithms are more computationaly heavy than Christofides, being guided by their parameters/configuration, even though Christofides' algorithm has the worst, worst-case time complexity, $O(N^3)$. \
A min-heap / priority queue ADT (`headers/PriorityQueue.h`) is now used by **Greedy**, dropping it from $O(N^3)$ to $O(N^2 \times \log N)$ (it keeps each vertex's cheapest insertion in the heap instead of rescanning every (vertex, edge) pair each step). \
**A caveat worth knowing**: the same heap does *not* help **MST / Prim** here, even though it is the textbook improvement ($O(E \times \log N)$). 
These are **complete** metric graphs ($E = \Theta(N^2)$), so a binary-heap Prim would be $O(N^2 \times \log N)$ — *strictly worse* than the dense $O(N^2)$ array version (a Fibonacci heap only ties it). 
The array scan is already optimal for dense graphs; the PQ is a pessimization there. 
See the note in `Prim_MST.c`. 
The same reasoning applies to Nearest Neighbour and Nearest Insertion (their "min over vertices" is best kept in a Prim-style array, not a heap).

---

## Compilation

### Prerequisites
- C Compiler (GCC recommended, but you can change that in Makefile).
- Make.
- POSIX system (Linux, macOS, WSL).
- Standard math library (`libm`).
- Python 3 (for PNG generation scripts).
- (Optional) Valgrind for memory checks; the [CodeQL CLI](https://github.com/github/codeql-action/releases) bundle for `make codeql`.

---

### Compilation Instructions

1. **Clone the repository:**

    ```bash
    git clone https://github.com/nelsonramosua/TSP
    cd TSP
    ```

2. **Build the project:**

    ```bash
    make
    ```

3. **Run the comparison tester:**

    ```bash
    # Run all tests
    ./TSP_COMPARISON

    # Run only first 3 graphs
    ./TSP_COMPARISON 3

    # Same, with a fixed RNG seed (repeats a run exactly; the seed is always printed)
    ./TSP_COMPARISON 3 42
    ```

    **Sample Output:**
    ```
    [Nearest Neighbour Heuristic]
        Cost: 97.00
        Path: A -> D -> C -> B -> A
    ```

4. **Clean the build:**

    ```bash
    make clean
    ```

**Note**: you can also run `` make run `` to compile and run automatically, and even ``make runvc`` to compile, run with valgrind and then clean, automatically.\
However, I caution you to not run past the first test graph with valgring, ad it will incredibly slow (test it!).\
Furthermore, you can pass, through terminal, the **number of tests you want to run**, pex: `` make run N=3 ``.\
**See Makefile for more info on this** (or run `` make help ``).

---

### Command Line Tool

`make` also builds `TSP`, which runs chosen algorithms on a [TSPLIB](http://comopt.ifi.uni-heidelberg.de/software/TSPLIB95/) file. No recompiling needed:

```bash
./TSP --list                                                  # algorithm ids
./TSP -f instances/berlin52.tsp -a lk,grasp,ils -r 20 -o 7542 # 20 runs of the stochastic ones, gap to the optimum 7542
./TSP -n 200 -s 7 -a all                                      # random instance, seed 7, everything that scales to it
./TSP -f instances/att48.tsp -a bnc -t att48.tour             # write the tour in TSPLIB format
./TSP -f instances/berlin52.tsp -a sa,grasp,ils --time 2      # same time for all: 2 s per run
./TSP -f instances/pr76.tsp -a ga,ils -r 20 -j 4              # 4 runs at a time
./TSP -f instances/ry48p.atsp -o 14422                        # asymmetric TSP
./TSP -f instances/A-n32-k5.vrp -o 784                        # vehicle routing
./TSP -f instances/C101.txt -o 828.94                         # vehicle routing with time windows
```

`--jobs` does not change the results or their order, only how long you wait; but if there are fewer free cores than jobs, each run's measured time goes up. With `--time`, results depend on the machine's speed, not just on the seed.

It supports the edge weight types `EUC_2D`, `CEIL_2D`, `MAN_2D`, `MAX_2D`, `GEO`, `ATT` and `EXPLICIT` (full and triangular matrices), plus Solomon's format for time windows.
Every tour is checked, and its cost recomputed, before being reported.

With `--csv` it prints one line per run, which `tools/plot_results.py` turns into a quality vs. time plot:

```bash
./TSP -f instances/berlin52.tsp -a all -r 20 -o 7542 --csv > results.csv
python3 tools/plot_results.py results.csv results.png
```

### Tests

```bash
make -j test            # all groups, in parallel
make -j test-sanitize   # same, with AddressSanitizer and UBSan
make fuzz               # damaged files for the TSPLIB and Solomon readers (FUZZ_SECONDS=20 FUZZ_SEED=1)
make fuzz-libfuzzer     # same with libFuzzer, which needs clang
```

### Web Demo

The [demo](https://nelsonramosua.github.io/TSP/demo/) runs this same C code, compiled to WebAssembly. To run it locally:

```bash
pip install ziglang     # a C compiler that targets WebAssembly
make demo               # http://localhost:8000/demo/
```

- **Maps:** an open one, or one with real roads and distances ([OpenStreetMap](https://www.openstreetmap.org/copyright) contributors, routed by OSRM; made by `tools/make_demo_maps.py`): the municipality of Oliveira do Bairro (47 places), the district of Aveiro (100), Portugal, the Iberian Peninsula, France and Italy (30 each), and Europe (100).
- **Problems:** one tour, one tour where there and back differ (wind on the open map, the roads themselves on the others), and deliveries by several vans, with or without set times (over several days on the largest maps).
- **Races:** two algorithms side by side.
- **Links and files:** "Copy link" shares the cities, the algorithm and the run. TSPLIB files can be opened and downloaded, and the downloads work with `./TSP`.

### Benchmarks

Every night, `tools/benchmark.py` runs all the algorithms on seven TSPLIB instances. [The results](https://nelsonramosua.github.io/TSP/benchmarks/) show quality against time, and how both changed from night to night. The seeds are fixed, so the quality only changes with the code: if an algorithm gets worse, or twice as slow, the nightly workflow fails.

```bash
make benchmark          # takes some minutes; the page then shows it with `make demo`, at http://localhost:8000/benchmarks/
```

---

### Static Analysis (CodeQL)

The same CodeQL security-and-quality analysis that runs in CI can be run locally:

```bash
make codeql
```

It first checks that the CodeQL CLI is installed (printing install instructions if not), then builds a database by tracing a clean build and analyses it, writing `codeql-results.sarif` and a findings summary. 
If the CLI is not on your `PATH`, point the target at it:

```bash
make codeql CODEQL=/path/to/codeql-bundle/codeql/codeql
```

Install the CLI from the [CodeQL bundle releases](https://github.com/github/codeql-action/releases) (`codeql-bundle-<os>.tar.gz`, which ships the C/C++ query packs). 
`make clean` removes the local database and SARIF.

---

## Example Results

**Graph: 12 European Cities** (Actual optimal: 9057.46 km)

| Algorithm | Cost | Error % |
|-----------|------|---------|
| Brute-Force | doesn't execute (n>10) | n/a |
| Brute-Force w/pruning | 9057.46 |  0% |
| Branch & Bound | 9057.46 | 0% |
| Held-Karp (exact) | 9057.46 | 0% |
| Nearest-Neighbour | 10942.56 | 20.8% |
| 2-opt on NN | 9982.25 | 10.2% |
| Or-opt on NN | 9057.46 | 0% |
| 3-opt on NN | 9057.46 | 0% |
| Lin-Kernighan on NN | 9057.46 | 0% |
| Greedy | 9668.3 | 6.7% |
| Nearest-Insertion | 9668.3 | 6.7% |
| Farthest-Insertion | 9057.46 | 0% |
| Clarke-Wright Savings | 9057.46 | 0% |
| Christofides | 10027.97 | 10.7% |
| Simulated Annealing | 9057.46 | 0% |
| Ant Colony | 9057.46 | 0% |
| Genetic Algorithm | 9057.46 | 0% |
| Tabu Search | 9057.46 | 0% |
| GRASP | 9057.46 | 0% |
| ISPO | 9057.46 | 0% |

**Graph: TSPLIB kroA100** (Actual optimal: 21 282) -- a mid-size instance filling the gap between Eil51 and A280. Stochastic methods: mean of 5 runs.

| Algorithm | Cost | Error % |
|-----------|------|---------|
| Branch & Cut | 21 282 (0.9 s) | 0% |
| Branch & Bound (1-tree) | 21 282 (above its default limit of 70 cities; takes a few seconds) | 0% |
| Nearest-Neighbour | 27 807 | 30.7% |
| Greedy | 24 243 | 13.9% |
| Nearest-Insertion | 25 742 | 21.0% |
| Farthest-Insertion | 23 373 | 9.8% |
| Clarke-Wright Savings | 23 048 | 8.3% |
| Christofides | 24 023 | 12.9% |
| 2-opt on NN | 22 148 | 4.1% |
| Or-opt on NN | 23 131 | 8.7% |
| 3-opt on NN | 21 856 | 2.7% |
| Lin-Kernighan on NN | 21 282 | 0% |
| Simulated Annealing | 21 702 | 2.0% |
| Tabu Search | 21 919 | 3.0% |
| GRASP | 21 282 | 0% |
| ISPO | 21 282 | 0% |
| Genetic Algorithm | 21 282 | 0% |
| Iterated Local Search | 21 282 | 0% |
| Ant Colony | disabled ($N > 60$) | n/a |

Everything built on the shared local search reaches the optimum here. Ant Colony is gated off: it takes some 15 s, and ends up 7.6% above.

**Graph: TSPLIB A280** (Actual optimal: 2579) -- the largest instance, showing which methods scale. Stochastic methods: mean of 5 runs.

| Algorithm | Cost | Error % |
|-----------|------|---------|
| Nearest-Neighbour | 3157 | 22.4% |
| Greedy | 2982 | 15.6% |
| Nearest-Insertion | 3095 | 20.0% |
| Farthest-Insertion | 3003 | 16.4% |
| Clarke-Wright Savings | 2827 | 9.6% |
| Christofides | 2891 | 12.1% |
| 2-opt on NN | 2761 | 7.1% |
| Or-opt on NN | 2853 | 10.6% |
| Lin-Kernighan on NN | 2639 | 2.3% |
| Simulated Annealing | 2787 | 8.1% |
| GRASP | 2585 | 0.2% |
| Iterated Local Search | 2579 | 0% |
| Branch & Cut | disabled ($N > 100$); proves 2579 in 1.3 s | 0% |
| ISPO | disabled ($N > 100$); reaches 2579, but in about 10 s | 0% |
| 3-opt / Ant Colony / Tabu / Genetic | disabled ($N > 100$; Ant Colony $N > 60$) | n/a |

Other than ISPO, all of these take around a second.

---

## Graphs

The project includes, out-of-the-box:

* The **Graph presented in AED Class 23**, `CreateGraphAula`.
* A **real-world Graph**, based on **Portuguese cities**, `CreatePortugal12CitiesGraph`.
* Another **real-world Graph**, based on **European cities**, `CreateEurope12CitiesGraph`, corroborating the results of this paper: https://www.researchgate.net/publication/362233733_Determining_Best_Travelling_Salesman_Route_of_12_Cities_of_Europe.
* **Predefined Matrix Graphs:** `CreateMatrixGraph15` and `CreateMatrixGraph20`.
* **Fixed Euclidean Graph:** `CreateEuclideanGraph15`.
* **Tiny boundary graphs:** `CreateTriangleGraph3` (the single-tour base case) and `CreateSquareGraph4` (smallest graph where a 2-Opt move helps) -- for exercising edge cases.
* **A non-metric graph:** `CreateNonMetricGraph8`, where the triangle inequality is deliberately violated; christofides' 1.5x guarantee does **not** hold here (it lands ~30% over the optimum) and the MST/HK-Lagrangian bounds loosen -- but Held-Karp still gives the exact optimum, so you can see the difference.
* **TSPLIB Graphs**: `CreateEil51Graph`, `CreateOliver30Graph`, `CreateSwiss42Graph`, `CreateBays29Graph`, `CreateKroA100Graph` and `CreateA280Graph` (for which ACTUAL best tour costs are presented).

For graphs with no known optimum, the driver measures errors against Held-Karp, which only runs up to $N = 20$. Above that, Branch & Bound (1-tree) and Branch & Cut still give the actual best tour, up to 70 and 100 cities. \
**Read `GraphFactory.c`** for more info on how you can pass the actualBestTourCost parameter to the Test Driver functions.

Graph outputs in DOT format are saved in `graphs/` and can be visualized directly in VSCODE with **Graphviz** extension or via terminal (or even pasted on their website):

```bash
dot -Tpng graphs/testGraph.dot -o graphs/testGraph.png
```
**Note**: Only if cities names are set for each vertex will the Tour and DOT generation use those names. Otherwise, the default is the vertex index (0 upto numVertices). See, pex, graphs/GraphAula.dot & Bays29Graph.dot.\
**Read `GraphFactory.c`** for more info on this.

---

## Notes
* Some of these will fail for very sparse graphs... Test it and try. That's connected to how TSP is defined.
* For small graphs ($N \le 12$), Exhaustive Search guarantees optimal results. The driver runs it up to 10 cities, and up to 12 with pruning.
* For medium-sized graphs ($N \le 100$), Branch & Cut finds the optimum, usually in seconds.
* For large graphs ($N > 100$), use Iterated Local Search. For a quick answer, Lin-Kernighan or GRASP; all run on A280 ($N=280$) in about a second or less.
3-Opt, Tabu, Genetic and ISPO are gated off above 100 cities in the driver, and Ant Colony above 60: they are much slower, and no better.
* Use the local-search improvements (2-Opt, Or-Opt, 3-Opt, Lin-Kernighan) as a post-processing step to refine heuristic solutions. 
At the moment, they are each applied to the Nearest Neighbour tour (Lin-Kernighan is the strongest, and scales best thanks to its candidate lists). 
They could just as well be chained (e.g. 2-Opt then Or-Opt) or run on any other construction heuristic... Try variations. :)
* Genetic Algorithm performance is highly dependent on parameters (the other metaheuristic algorithms are as well). 
It *used* to be by far the heaviest allocator -- it created and destroyed whole Populations and Individuals every generation -- but that was reworked (see `GeneticAlgorithm.c`): it now reuses two pre-allocated populations across all generations, keeps each population's paths in one contiguous pool, and selects parents by pointer. 
Allocation is now O(population) for the whole run instead of O(population × generations), and results are reproducible for a fixed RNG seed. 
It can still be comparatively slow because of the population-wide crossover/fitness/sort work done each generation.

---

## Vehicle Routing (CVRP)

`implementations/vrp/CVRP.c` solves the *capacitated vehicle routing problem*: several vehicles of limited capacity leave one depot and together serve every customer, minimising total distance.

* **Clarke-Wright savings**, in the setting it was invented for.
* **Ruin & recreate**: repeatedly takes out a few neighbouring customers and reinserts each where it is cheapest, accepting results as Simulated Annealing does. In about a second or less, it finds the optimum of E-n22-k4 (375) with all of 20 seeds, and that of A-n32-k5 (784) with 16 of them; the other 4 stop 5.5% above.

The number of vehicles is not limited; the solution uses as many routes as minimise the distance.

**Time windows (VRPTW)** are optional: each customer has an earliest and a latest time for service to start, and a service duration; vehicles that arrive early wait. Both methods respect them. Ruin & recreate finds the best known solution of Solomon's C101 (100 customers, 828.94) in a few seconds.
Many papers minimise the number of vehicles first and the distance second; here only distance counts, so compare with that in mind.

## Asymmetric TSP (ATSP)

In a city with one-way streets, going from A to B may not cost the same as from B to A. 
Most moves used here (2-Opt, Lin-Kernighan...) reverse part of the tour, which then changes the cost of every edge in it. `implementations/atsp/ATSP.c` is an Iterated Local Search that only exchanges stretches of the tour, never reversing them.

Slightly worse tours are accepted at first, as in Simulated Annealing: with improvements only, it often got stuck.

On the TSPLIB instances tried, up to 170 cities, it averages at most 0.1% over the optimum (the worst single run was 0.6% over), and always finds that of br17 (39) and ftv33 (1286). For these instances `TSP` also offers Nearest Neighbour and Held-Karp's exact dynamic programming (up to 20 cities), which work on directed graphs too.

---

## Adding Custom Graphs

For a TSPLIB file, just use the command line tool (above). To add a graph to the comparison driver:

### Step 1: Add prototype in `GraphFactory.h`
```c
NamedGraph* CreateMyCustomGraph(void);
```

### Step 2: Implement in `GraphFactory.c`
```c
NamedGraph* CreateMyCustomGraph(void) {
    NamedGraph* ng = NamedGraphCreate(5);
    GraphFactory_AddEdgeByCityNames(ng, "A", "B", 120.5);
    ...
    _writeDOT(ng, "MyGraph");
    return ng;
}
```

### Step 3: Add to test array in `TSPTest.c`
```c
{CreateMyCustomGraph, "My Graph", -1},
```

**Note**: See GraphFactory.c for more info on how to add your own graphs. The pipeline is described in detail there.

---

## Troubleshooting

**Q: Getting "Too many vertices" error?**  
A: Exact algorithms are disabled for N > 20. Use `-1` for optimal cost or provide known value (if, for instance, you're adding a TSPLIB graph).

**Q: Valgrind shows errors with -march=native?**  
A: Use `make runvc` which compiles without that flag.

**Q: Genetic Algorithm is very slow?**  
A: Reduce `GA_NUM_GENERATIONS` in `headers/Metaheuristics.h`.

---

## Resources used
* **Main resource used:** https://youtu.be/GiDsjIBOVoA?si=zEtD3WFBlUYQO_LN 
* https://cse442-17f.github.io/Traveling-Salesman-Algorithms/
* https://algorithms.discrete.ma.tum.de/graph-algorithms/hierholzer/index_en.html
* https://alon.kr/posts/christofides
* https://en.wikipedia.org/wiki/Blossom_algorithm
* "Combinatorial Optimization" by Korte & Vygen (for the weighted Blossom algorithm)
* https://www.geeksforgeeks.org/dsa/travelling-salesman-problem-greedy-approach/
* https://youtu.be/oXb2nC-e_EA?si=3G2oxIMb31RO8N8n
* https://www.researchgate.net/publication/271285365_ISPO_A_New_Way_to_Solve_Traveling_Salesman_Problem
* https://www.sciencedirect.com/science/article/pii/S0377221796002147
* https://github.com/corail-research/learning-hk-bound/blob/main/solver/src/hk2.cc
* (and a few more, indicated in their respective C files).

--- 

## Contributing

Contributions are welcome! Please:

1. Fork the repository.
2. Create a branch for your feature or new implementation (`git checkout -b feature/newTSPAlgorithm`).
3. Commit your changes (`git commit -m 'Add some newTSPAlgorithm'`).
4. Push to the branch (`git push origin feature/newTSPAlgorithm`).
5. Open a Pull Request, which I will, then, analyze and approve.

### Guidelines

- Keep code clean and well documented.
- Follow existing code style (important!).
- Add tests for new features.
- Test with valgrind
- Update documentation.
- Maintain zero-dependency philosophy.

---

## Acknowledgments

- AED Professors at Universidade de Aveiro: Dr. Joaquim Madeira, Dr. João Manuel Rodrigues & Dr. Tomás Oliveira e Silva.
- Authors of all the papers, videos, blog posts, etc. used, referenced either above or in the C files they were used.
- All (eventual) contributors and testers.

---

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

---

## Author

**Nelson Ramos**
- GitHub: [@nelsonramosua](https://github.com/nelsonramosua).
- LinkedIn: [Nelson Ramos](https://www.linkedin.com/in/nelsonrocharamos/).

November 2025 - January 2026 - September 2026 - December 2026.

(This project, once again I remind you, used work of other people on the internet, that can be found in the links throughout its implementations)!

---

*For questions, suggestions or bugs, please open an [issue](https://github.com/nelsonramosua/TSP/issues).*