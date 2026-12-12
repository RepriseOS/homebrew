#include "pacing.h"
#include <assert.h>
#include <limits.h>

int main(void)
{
    /* A 40 ms timer with late wakeups must still fit the 62 ms callback. */
    assert(phone_timer_wait(40, 22, true, 62) == 20);
    assert(phone_timer_wait(12, 50, true, 62) == 6);
    assert(phone_timer_wait(3, 59, true, 62) == 0);
    assert(phone_timer_wait(4, 59, true, 62) < 0);
    assert(phone_timer_wait(1, 62, true, 62) < 0);
    assert(phone_timer_wait(40, 0, false, 62) < 0);
    assert(phone_timer_wait(-1, 0, true, 62) < 0);
    assert(phone_timer_wait(LLONG_MAX, 0, true, 62) < 0);

    /* Preserve the original short waits for other ports. */
    assert(phone_timer_wait(2, 15, false, 0) == 0);
    assert(phone_timer_wait(2, 16, false, 0) < 0);
    assert(phone_timer_wait(24, 4, true, 0) == 24);
    assert(phone_timer_wait(24, 5, true, 0) < 0);
    assert(phone_timer_wait(25, 0, true, 0) < 0);
    return 0;
}
