#ifndef PHONEME_PACING_H
#define PHONEME_PACING_H

#include <stdbool.h>

/* Negative yields to the host, zero lets phoneME recheck its timers. */
static inline int phone_timer_wait(long long ms, unsigned elapsed, bool paced, unsigned period)
{
    if (ms <= 0) return -1;
    if (ms <= 2 && elapsed < 16) return 0;
    if (!paced) return -1;

    if (!period) {
        if (ms <= 24 && elapsed <= 28 - ms) return (int)ms;
        return -1;
    }

    /* A host refresh can miss the deadline, and OS sleeps can overshoot.
       Recheck between shorter sleeps, bounded by one game frame. */
    if (elapsed >= period || ms > period - elapsed) return -1;
    if (ms <= 3) return 0;
    return (int)(ms / 2);
}

#endif
