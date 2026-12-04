#include "profile_hooks.h"
#include "eapp.h"
#include "eapp_libc.h"
#include "osos-2.0.5.h"
#include "vm/vm.h"

/* All observations stay in bounded rings until shutdown. Java class metadata
 * remains valid until vm_shutdown, including methods from completed threads. */
enum { FRAME_CAP = 1024, SAMPLE_CAP = 8192 };
struct frame_record {
    uint32_t us[PROFILE_AREAS], count[PROFILE_COUNTS], max_gap;
    int state, x, y;
    unsigned modes;
};
struct java_sample {
    uint32_t frame;
    Method *method, *caller;
};

/* -1 selects normal capture. The emulator can pin either mode for an A/B run. */
volatile int profile_mode_override = -1;
bool profile_detail;
static bool active;
static enum profile_area area;
static struct frame_record pending, frames[FRAME_CAP];
static struct java_sample samples[SAMPLE_CAP];
static uint32_t frame_count, sample_count, last, java_us, next_sample, random_state = 1;

static uint32_t clock_us(void)
{
    uint32_t now;
    Clock_ReadMicroseconds(&now);
    return now;
}

static void account(uint32_t now)
{
    uint32_t elapsed = now - last;
    pending.us[area] += elapsed;
    if (area == PROFILE_JAVA) java_us += elapsed;
    if (area == PROFILE_OUTSIDE && elapsed > pending.max_gap) pending.max_gap = elapsed;
    last = now;
}

void profile_resume(void)
{
    uint32_t now = clock_us();
    if (active) account(now);
    last = now;
    active = true;
    bool gameplay = frame_count && frames[(frame_count - 1) % FRAME_CAP].state == 13;
    profile_detail = profile_mode_override < 0 ? (!gameplay || frame_count % 24 < 16)
                                               : profile_mode_override != 0;
    area = profile_detail ? PROFILE_RUNTIME : PROFILE_UNPROFILED;
    pending.modes |= profile_detail ? 2u : 1u;
}

void profile_pause(void)
{
    if (active) account(clock_us());
    active = false;
    profile_detail = false;
}

void profile_end_callback(int *unused)
{
    (void)unused;
    if (!active) return;
    account(clock_us());
    area = PROFILE_OUTSIDE;
    profile_detail = false;
}

int profile_enter(enum profile_area next)
{
    if (!active) return -1;
    account(clock_us());
    int previous = area;
    area = next;
    return previous;
}

void profile_leave(int *previous)
{
    if (*previous < 0 || !active) return;
    account(clock_us());
    area = (enum profile_area)*previous;
}

void profile_count(enum profile_count kind, unsigned amount)
{
    if (active) pending.count[kind] += amount;
}

void profile_sample(Thread *thread)
{
    if (!active || thread->depth < 1) return;
    uint32_t executed = java_us + (clock_us() - last);
    if ((int32_t)(executed - next_sample) < 0) return;
    random_state = 1664525u * random_state + 1013904223u;
    next_sample = executed + 5000 + (random_state >> 22) * 4;
    Frame *f = &thread->frames[thread->depth - 1];
    samples[sample_count++ % SAMPLE_CAP] = (struct java_sample){
        frame_count, f->m, thread->depth > 1 ? f[-1].m : NULL
    };
}

void profile_present(void)
{
    if (!active) return;
    account(clock_us());
    pending.state = game_profile_scene(&pending.x, &pending.y);
    frames[frame_count++ % FRAME_CAP] = pending;
    pending = (struct frame_record){.modes = profile_detail ? 2u : 1u};
}

struct csv_writer {
    struct eapp_file *file;
    size_t used;
    bool failed;
    char bytes[8192];
};
static struct csv_writer csv;

static void flush(void)
{
    if (csv.used && !csv.failed)
        csv.failed = eapp_file_write(csv.file, csv.bytes, csv.used) != (int)csv.used;
    csv.used = 0;
}

static void row(const char *format, ...)
{
    if (csv.failed) return;
    va_list args;
    va_start(args, format);
    int size = eapp_format_list(csv.bytes + csv.used, sizeof csv.bytes - csv.used, format, args);
    va_end(args);
    if ((size_t)size >= sizeof csv.bytes - csv.used) {
        flush();
        va_start(args, format);
        size = eapp_format_list(csv.bytes, sizeof csv.bytes, format, args);
        va_end(args);
    }
    if ((size_t)size < sizeof csv.bytes) csv.used += size;
    else csv.failed = true;
}

static void close_csv(void)
{
    flush();
    eapp_file_close(csv.file);
    if (csv.failed || eapp_file_error()) eapp_log("Could not finish Sonic profile report");
    csv.used = 0;
    csv.failed = false;
}

static void save_frames(uint32_t first)
{
    csv.file = eapp_data_open("profile-frames.csv", EAPP_FILE_WRITE);
    if (!csv.file) { eapp_log("Could not open frame profile"); return; }
    row("frame,mode,phase,state,camera_x,camera_y,frame_us,outside_us,runtime_us,java_us,native_us,draw_us,"
        "screen_us,jar_io_us,inflate_us,decode_us,gc_us,sleep_us,audio_us,unprofiled_us,max_callback_gap_us,"
        "blits,clipped_pixels,jar_reads,requested_bytes,inflates,collections\n");
    for (uint32_t i = first; i < frame_count; ++i) {
        const struct frame_record *f = &frames[i % FRAME_CAP];
        uint32_t total = 0;
        for (int j = 0; j < PROFILE_AREAS; ++j) total += f->us[j];
        const struct frame_record *prev = i > first ? &frames[(i - 1) % FRAME_CAP] : NULL;
        const char *phase = "other";
        if (f->state == 4) phase = "loading";
        if (f->state == 13) {
            if (!prev || prev->state != 13) phase = "game_entry";
            else if (f->x != prev->x || f->y != prev->y) phase = "scrolling";
            else phase = "stationary_camera";
        }
        const char *mode = "transition";
        if (f->modes == 1) mode = "baseline";
        if (f->modes == 2) mode = "full";
        row("%u,%s,%s,%d,%d,%d,%u", i, mode, phase, f->state, f->x, f->y, total);
        for (int j = 0; j < PROFILE_AREAS; ++j) row(",%u", f->us[j]);
        row(",%u", f->max_gap);
        for (int j = 0; j < PROFILE_COUNTS; ++j) row(",%u", f->count[j]);
        row("\n");
    }
    close_csv();
}

static void save_samples(uint32_t first_frame)
{
    csv.file = eapp_data_open("profile-java.csv", EAPP_FILE_WRITE);
    if (!csv.file) { eapp_log("Could not open Java profile"); return; }
    row("frame,method,caller\n");
    uint32_t first = sample_count > SAMPLE_CAP ? sample_count - SAMPLE_CAP : 0;
    for (uint32_t i = first; i < sample_count; ++i) {
        const struct java_sample *s = &samples[i % SAMPLE_CAP];
        if (s->frame < first_frame || s->frame >= frame_count) continue;
        Method *m = s->method, *c = s->caller;
        row("%u,%s.%s%s,", s->frame, m->cls->name, m->name, m->desc);
        if (c) row("%s.%s%s", c->cls->name, c->name, c->desc);
        row("\n");
    }
    close_csv();
}

void profile_save(void)
{
    profile_pause();
    if (frame_count) {
        uint32_t first = frame_count > FRAME_CAP ? frame_count - FRAME_CAP : 0;
        save_frames(first);
        save_samples(first);
    }
    frame_count = sample_count = java_us = next_sample = 0;
    random_state = 1;
    pending = (struct frame_record){0};
    game_profile_reset();
}
