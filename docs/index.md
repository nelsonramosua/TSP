---
layout: default
title: Home
---

# TSP Solver

[![Language](https://img.shields.io/badge/language-C-blue.svg)](https://devdocs.io/c/)
[![License](https://img.shields.io/badge/license-MIT-green.svg)](https://github.com/nelsonramosua/TSP/blob/main/LICENSE)
[![CI Status](https://github.com/nelsonramosua/TSP/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/nelsonramosua/TSP/actions)

An educational implementation of **algorithms** to solve the Traveling Salesman Problem, written from scratch in pure C.

---

## Links

- **[Interactive demo]({{ "/demo/" | relative_url }})**: watch the algorithms run in your browser, on an open map or on real roads, from one municipality to all of Europe, or race two of them
- **[Nightly benchmarks]({{ "/benchmarks/" | relative_url }})**: how good and how fast each algorithm is
- [GitHub Repository](https://github.com/nelsonramosua/TSP)
- [README]({{ "/README.html" | relative_url }})
- [Architecture]({{ "/ARCHITECTURE.html" | relative_url }})
- [Changelog]({{ "/CHANGELOG.html" | relative_url }})
- [Contributing Guide]({{ "/CONTRIBUTING.html" | relative_url }})
- [Report a Bug](https://github.com/nelsonramosua/TSP/issues/new?template=bug_report.yml)
- [Propose an Algorithm](https://github.com/nelsonramosua/TSP/issues/new?template=new_algorithm.yml)

---

## Implemented Algorithms

| Algorithm | Type | Worst-case |
|:---|:---:|:---:|
| Exhaustive Search | Exact | O(N!) |
| Exhaustive Search with Pruning | Exact | O(N!) |
| Branch & Bound | Exact | O(N!) worst case |
| Branch & Bound (1-tree) | Exact | exponential, O(N²) per bound |
| Branch & Cut | Exact | exponential |
| Held-Karp | Exact | O(N² × 2^N) |
| Nearest Neighbour | Heuristic | O(N²) |
| Greedy | Heuristic | O(N² × log N) |
| Nearest Insertion | Heuristic | O(N³) |
| Farthest Insertion | Heuristic | O(N³) |
| Clarke-Wright Savings | Heuristic | O(N² × log N) |
| Christofides | Heuristic | O(N³) |
| 2-Opt Improvement | Meta-heuristic | O(N × k) per pass (candidate lists) |
| Or-Opt Improvement | Meta-heuristic | O(N × k) per pass (candidate lists) |
| 3-Opt Improvement | Meta-heuristic | O(N³) |
| Lin-Kernighan | Meta-heuristic | O(N) per move at worst |
| Simulated Annealing | Meta-heuristic | O(N³ × multiplier) |
| Ant Colony Optimization | Meta-heuristic | O(N³ × iterations) |
| Genetic Algorithm | Meta-heuristic | O(N² × gen × pop) |
| Tabu Search | Meta-heuristic | O(N² × iterations) |
| GRASP | Meta-heuristic | O(iterations × (N² + descent)) |
| Iterated Local Search | Meta-heuristic | O(N) per kick |
| ISPO | Meta-heuristic | O(particles × iterations × N²) |

Plus two lower bound utilities: **MST Lower Bound** and **Held-Karp Lagrangian Relaxation**, and solvers for the **asymmetric TSP** and the **capacitated vehicle routing problem** (CVRP), with or without time windows.

---

## Quick Start

```bash
git clone https://github.com/nelsonramosua/TSP
cd TSP
make
./TSP_COMPARISON 3    # run first 3 graphs
./TSP -f instances/berlin52.tsp -a lk,ils    # chosen algorithms on a TSPLIB file
```

Or with Docker:

```bash
docker pull nelsonramosua/tsp:latest
docker run --rm nelsonramosua/tsp 3
```

---

## Example Results — 12 European Cities

Actual optimal: **9057.46 km**

| Algorithm | Cost | Error % |
|---|---|---|
| Held-Karp (exact) | 9057.46 | 0% |
| Brute-Force w/ Pruning | 9057.46 | 0% |
| Branch & Bound | 9057.46 | 0% |
| Simulated Annealing | 9057.46 | 0% |
| Ant Colony | 9057.46 | 0% |
| Genetic Algorithm | 9057.46 | 0% |
| Tabu Search | 9057.46 | 0% |
| GRASP | 9057.46 | 0% |
| ISPO | 9057.46 | 0% |
| Farthest Insertion | 9057.46 | 0% |
| Clarke-Wright Savings | 9057.46 | 0% |
| Or-opt on NN | 9057.46 | 0% |
| 3-opt on NN | 9057.46 | 0% |
| Lin-Kernighan on NN | 9057.46 | 0% |
| Greedy | 9668.3 | 6.7% |
| Nearest Insertion | 9668.3 | 6.7% |
| Christofides | 10027.97 | 10.7% |
| 2-Opt on NN | 9982.25 | 10.2% |
| Nearest Neighbour | 10942.56 | 20.8% |

---

## System Overview

![System Overview](systemOverview.png)