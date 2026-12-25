// LowerBound_HeldKarp.h - Held-Karp's Lagrangian Relaxation Lower Bound header.
//
// Nelson Ramos, 124921.
//
// November, 2025.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

// https://youtu.be/GiDsjIBOVoA?si=zEtD3WFBlUYQO_LN
// Read README.md.

#ifndef _LOWER_BOUND_HELD_KARP_H_
#define _LOWER_BOUND_HELD_KARP_H_

#include "../TravelingSalesmanProblem.h"

// Held-Karp's Lagrangian Relaxation Lower Bound Configuration
#define MAX_ITERS 1000         // most subgradient iterations
#define INITIAL_LAMBDA 2.0     // step size factor...
#define PATIENCE 20            // ...halved after this many iterations without improvement...
#define MIN_LAMBDA 1e-4        // ...until it gets this small
#define FIXED_START_ROOT 0     // fixed start root

#endif // _LOWER_BOUND_HELD_KARP_H_