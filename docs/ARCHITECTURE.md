# TSP Project Architecture

The images in the README are made from these diagrams: after changing one, run `make diagrams`.

## System Overview
```mermaid
graph TB
    subgraph "Programs"
        Driver[TSP_COMPARISON: comparison driver]
        CLI[TSP: command line tool]
        Web[Web demo, in WebAssembly]
        Tests[Automated tests]
        Fuzz[Fuzzer]
        Bench[Nightly benchmark]
    end

    Registry[AlgorithmRegistry: every TSP algorithm behind one signature]

    subgraph "Algorithms"
        Exact[Exact methods]
        Heur[Heuristics]
        Meta[Meta-heuristics]
        ATSP[Asymmetric TSP]
        Bounds[Lower bounds]
        VRP[Vehicle routing]
    end

    subgraph "Input"
        Factory[GraphFactory: predefined and random graphs]
        Reader[TSPLIB and Solomon readers]
    end

    subgraph "Shared engines"
        LP[Linear programming]
        LS[Local search]
        Blossom[Blossom matching]
        MST[Prim MST]
    end

    subgraph "Core data structures"
        Tour[Tour]
        Matrix[DistanceMatrix]
        Neighbours[NeighbourList]
        Named[NamedGraph]
        Queue[PriorityQueue]
        Graph[Graph]
        Hash[HashMap]
    end

    Bench --> CLI
    CLI --> Registry
    Web --> Registry
    Tests --> Registry
    Driver --> Exact & Heur & Meta & Bounds
    Driver --> Factory
    CLI --> Reader & Factory & VRP
    Web --> VRP
    Tests --> Reader & VRP
    Fuzz --> Reader

    Registry --> Exact & Heur & Meta & ATSP
    Registry --> Tour

    Exact --> LP
    Exact --> Meta
    Meta --> LS
    Heur --> Blossom & MST
    Bounds --> MST

    LS --> Matrix & Neighbours
    ATSP --> Matrix & Neighbours
    VRP --> Matrix
    Heur --> Queue
    Neighbours --> Queue
    Matrix --> Graph
    MST --> Graph
    Factory --> Named
    Reader --> Named
    Named --> Graph & Hash
```

## Data Flow
```mermaid
sequenceDiagram
    actor User
    participant Program as Driver, CLI or demo
    participant Source as GraphFactory or file reader
    participant Algorithm
    participant Tour

    User->>Program: graph, algorithms, seed
    Program->>Source: create or read the graph
    Source-->>Program: NamedGraph
    loop each algorithm and run
        Program->>Algorithm: const Graph*
        Algorithm->>Algorithm: distance matrix, search
        opt demo and GIFs only
            Algorithm-->>Program: each step (Trace)
        end
        Algorithm->>Tour: TourCreate
        Tour-->>Program: Tour, or NULL if none was found
        Program->>Program: check the tour and its cost
    end
    Program-->>User: tours, costs, gaps, times
```

The web demo skips the reader: JavaScript hands the distances over, and reads the recorded steps back from memory.

## Module Dependencies
```mermaid
graph LR
    Driver[TSPTest.c] --> Factory[GraphFactory.c]
    Driver --> Exact[exact/*]
    Driver --> Heur[heuristics/*]
    Driver --> Meta[metaheuristics/*]
    Driver --> Bounds[lowerBounds/*]

    Benchmark[benchmark.py] --> CLI[TSP.c]
    CLI --> Registry[AlgorithmRegistry.c]
    CLI --> TSPLIB[TSPLIB.c]
    CLI --> CVRP[CVRP.c]
    CLI --> Factory
    Web[tsp_wasm.c] --> Registry
    Web --> CVRP
    Tests[run_tests.c] --> Registry
    Tests --> CVRP
    Tests --> TSPLIB
    Fuzz[fuzz_readers.c] --> TSPLIB

    Registry --> Exact
    Registry --> Heur
    Registry --> Meta
    Registry --> ATSP[ATSP.c]

    BranchAndCut[BranchAndCut.c] --> LinearProgram[LinearProgram.c]
    BranchAndCut --> OneTree[BranchAndBoundOneTree.c]
    BranchAndCut --> ILS
    OneTree --> ILS[IteratedLocalSearch.c]
    ILS --> LocalSearch[LocalSearch.c]
    Others[LinKernighan.c, GRASP.c, ISPO.c, GeneticAlgorithm.c] --> LocalSearch
    LocalSearch --> NeighbourList[NeighbourList.c]
    LocalSearch --> DistanceMatrix[DistanceMatrix.c]
    TwoOpt[TwoOpt.c, OrOpt.c] --> NeighbourList
    ATSP --> NeighbourList
    ATSP --> DistanceMatrix
    CVRP --> DistanceMatrix

    Christofides[Christofides.c] --> Blossom[blossom/]
    Christofides --> Prim[Prim_MST.c]
    Bounds --> Prim
    Greedy[Greedy.c] --> PriorityQueue[PriorityQueue.c]
    NeighbourList --> PriorityQueue
    NeighbourList --> Graph
    DistanceMatrix --> Graph[Graph.c]
    Prim --> Graph

    Factory --> NamedGraph[NamedGraph.c]
    TSPLIB --> NamedGraph
    NamedGraph --> Graph
    NamedGraph --> HashMap[HashMap.c]
    Graph --> SortedList[SortedList.c]
```
Files grouped by folder (such as `exact/*`) also contain the ones shown on their own, like `BranchAndCut.c`.

---

For usage, see README.md
