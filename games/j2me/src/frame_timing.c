#include "frame_timing.h"
#include "eapp.h"
#include "eapp_libc.h"

/* Keep the last two minutes in RAM. Writing while playing would affect the
 * frame times, particularly on hard disks. */
enum { WINDOWS = 24, WINDOW_MS = 5000 };
static struct window {
    uint32_t elapsed, frames, vm, sleep, audio, output, outside;
} windows[WINDOWS];
static unsigned current;
static uint32_t previous_end;
static int continuous;

void timing_pause(void)
{
    continuous = 0;
}

void timing_finish(uint32_t start, uint32_t vm_end, uint32_t audio_end,
                   uint32_t sleep_ms, uint32_t frames)
{
    uint32_t end = eapp_ticks_ms();
    uint32_t outside = continuous ? start - previous_end : 0;
    previous_end = end;
    continuous = 1;

    struct window *w = &windows[current];
    if (w->elapsed >= WINDOW_MS) {
        current = (current + 1) % WINDOWS;
        w = &windows[current];
        *w = (struct window){0};
    }
    w->elapsed += end - start + outside;
    w->outside += outside;
    w->frames += frames;
    w->vm += vm_end - start - sleep_ms;
    w->sleep += sleep_ms;
    w->audio += audio_end - vm_end;
    w->output += end - audio_end;
}

void timing_save(void)
{
    static char report[128 + WINDOWS * 96];
    int used = eapp_format(report, sizeof report,
        "elapsed_ms,frames,vm_ms,sleep_ms,audio_ms,output_ms,outside_callback_ms\n");
    for (unsigned i = 1; i <= WINDOWS; ++i) {
        const struct window *w = &windows[(current + i) % WINDOWS];
        if (w->elapsed)
            used += eapp_format(report + used, sizeof report - used, "%u,%u,%u,%u,%u,%u,%u\n",
                                w->elapsed, w->frames, w->vm, w->sleep, w->audio,
                                w->output, w->outside);
    }
    if (windows[current].elapsed && eapp_data_write("frame-times.csv", report, used) < 0)
        eapp_log("Could not write frame timings");
    memset(windows, 0, sizeof windows);
    current = 0;
    timing_pause();
}
