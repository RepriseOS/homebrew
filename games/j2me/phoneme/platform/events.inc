#include <jvm.h>
#include <midp_logging.h>
#include <midpEvents.h>
#include <midp_thread.h>
#include "mastermode_check_signal.h"
#include <timer_queue.h>
extern int ipod_next_key(int *key, int *action);
extern void ipod_idle(long long timeout);
void checkForSystemSignal(MidpReentryData *signal, MidpEvent *event, jlong timeout) {
    int key, action;
    TimerHandle *timer = peek_timer();
    if (timer) {
        jlong remaining = get_timer_wakeup(timer) - JVM_JavaMilliSeconds();
        if (remaining <= 0) { wakeup_timer(timer); return; }
        if (timeout < 0 || remaining < timeout) timeout = remaining;
    }
    if (!ipod_next_key(&key, &action)) {
        if (timeout) ipod_idle(timeout);
        if (!ipod_next_key(&key, &action)) return;
    }
    signal->waitingFor = UI_SIGNAL;
    event->type = MIDP_KEY_EVENT;
    event->CHR = key;
    event->ACTION = action;
}
