// Timer.h - wall-clock timing that is not affected by clock adjustments.
//
// Nelson Ramos, 124921.
//
// December, 2026.
//
// You may freely use and change this code, it has no warranty, and it is not necessary to give me credit.

#ifndef _TIMER_H_
#define _TIMER_H_

#include <time.h>

// seconds since an arbitrary point; only differences are meaningful
static inline double TimerNow(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

#endif // _TIMER_H_