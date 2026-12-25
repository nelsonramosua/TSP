# TSP Project Architecture

## System Overview
```mermaid
graph TB
    subgraph "User Interface"
        A[TSPTest.c]
        N[TSP.c]
        O[Web demo]
        P[tests]
        Q[AlgorithmRegistry]
        R[TSPLIB reader]
    end
    
    subgraph "Core Data Structures"
        B[Tour ADT]
        C[Graph ADT]
        D[NamedGraph]
        E[HashMap]
        L[PriorityQueue]
        M[NeighbourList]
    end
    
    subgraph "Algorithms"
        F[Exact Methods]
        G[Heuristics]
        H[Meta-heuristics]
    end
    
    subgraph "Utilities"
        I[Prim MST]
        J[Blossom]
        K[GraphFactory]
    end
    
    A --> B
    A --> C
    A --> K
    N --> Q
    O --> Q
    P --> Q
    N --> R
    Q --> F
    Q --> G
    Q --> H
    R --> D
    
    D --> C
    D --> E
    
    F --> C
    G --> C
    H --> C
    
    G --> J
    G --> L
    H --> M
    M --> L
    I --> C
```

## Data Flow
```mermaid
sequenceDiagram
    participant User
    participant TSPTest
    participant Factory
    participant Algorithm
    participant Tour
    
    User->>TSPTest: Run test
    TSPTest->>Factory: Create graph
    Factory-->>TSPTest: NamedGraph
    TSPTest->>Algorithm: Solve TSP
    Algorithm->>Tour: Build solution
    Tour-->>TSPTest: Final tour
    TSPTest-->>User: Display results
```

## Module Dependencies
```mermaid
graph LR
    Graph[Graph.c] --> SortedList[SortedList.c]
    NamedGraph[NamedGraph.c] --> Graph
    NamedGraph --> HashMap[HashMap.c]
    
    Exact[Exact/*] --> Graph
    Heuristic[Heuristics/*] --> Graph
    Meta[Meta/*] --> Graph
    
    Christofides[Christofides] --> Blossom[Blossom]
    Christofides[Christofides] --> Graph
    Greedy[Greedy] --> PriorityQueue[PriorityQueue.c]
    LinKernighan[Lin-Kernighan, ILS, GRASP, ISPO, GA] --> LocalSearch[LocalSearch.c]
    LocalSearch --> NeighbourList[NeighbourList.c]
    LocalSearch --> DistanceMatrix[DistanceMatrix.c]
    NeighbourList --> PriorityQueue
    Bounds[LowerBounds/*] --> Prim[Prim_MST]
    
    Test[TSPTest.c] --> Factory[GraphFactory.c]
    Test --> Exact
    Test --> Heuristic
    Test --> Meta

    Registry[AlgorithmRegistry.c] --> Exact
    Registry --> Heuristic
    Registry --> Meta
    OneTree[BranchAndBoundOneTree] --> LinKernighan
    BranchAndCut[BranchAndCut] --> LinearProgram[LinearProgram.c]
    BranchAndCut --> OneTree
    BranchAndCut --> LinKernighan
    Registry --> ATSP[ATSP.c]
    ATSP --> NeighbourList
    CVRP[CVRP.c] --> Graph
    CLI[TSP.c] --> Registry
    CLI --> TSPLIB[TSPLIB.c]
    CLI --> CVRP
    TSPLIB --> NamedGraph
    Tests[run_tests.c] --> Registry
    Fuzz[fuzz_readers.c] --> TSPLIB
    Benchmark[benchmark.py] --> CLI
    Web[tsp_wasm.c] --> Registry
    Web --> CVRP
```
---

For usage, see README.md