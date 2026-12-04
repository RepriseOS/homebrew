#include "audio.h"
#include "frame_timing.h"
#include "profile_hooks.h"
#include "port.h"
#include "eapp_draw.h"
#include "eapp_libc.h"
#include "osos-2.0.5.h"
#include "midp/midp.h"
#include "util/zip.h"
#include "vm/vm.h"
#include <setjmp.h>

__attribute__((weak)) void game_register_natives(void) {}

int vm_frame_slice(uint32_t *sleep_ms);

#ifndef J2ME_FRAME_BUDGET_MS
#define J2ME_FRAME_BUDGET_MS 32
#endif

#ifndef PHONE_WIDTH
#define PHONE_WIDTH EAPP_SCREEN_WIDTH
#define PHONE_HEIGHT EAPP_SCREEN_HEIGHT
#endif

#ifndef JAVA_HEAP_BYTES
#define JAVA_HEAP_BYTES (656 * 1024)
#endif
#ifdef J2ME_LARGE_HEAP
static uint8_t *arena;
static bool system_arena;

#ifdef J2ME_GROWABLE_HEAP
static struct {
    void *data;
    bool system_heap;
} extra_arenas[16];
static unsigned extra_count;

static uint8_t *allocate_region(size_t *size, size_t minimum, bool *system_heap)
{
    void *(*allocate)(uint32_t) = (void *)ADDR_Heap_Allocate;
    for (;;) {
        void *block = allocate(*size);
        if (block) {
            *system_heap = true;
            return block;
        }
        block = eapp_alloc(*size);
        if (block) {
            *system_heap = false;
            return block;
        }
        if (*size <= minimum) return NULL;
        *size /= 2;
        *size &= ~(size_t)7;
        if (*size < minimum) *size = minimum;
    }
}

uint8_t *eapp_extend_java_heap(size_t *size, size_t minimum)
{
    if (extra_count == sizeof extra_arenas / sizeof *extra_arenas) return NULL;
    bool system = false;
    uint8_t *block = allocate_region(size, minimum, &system);
    if (block) {
        extra_arenas[extra_count].data = block;
        extra_arenas[extra_count++].system_heap = system;
    }
    return block;
}
#endif

uint8_t *eapp_java_heap(size_t *size)
{
#ifdef J2ME_GROWABLE_HEAP
    if (*size > 4 * 1024 * 1024) *size = 4 * 1024 * 1024;
    arena = allocate_region(size, 512 * 1024, &system_arena);
    return arena;
#else
    arena = eapp_alloc(*size);
    if (arena) return arena;

    /* GameMemory can have plenty of space split across small blocks.
     * The OSOS main heap can provide the contiguous arena the GC needs. */
    void *(*allocate)(uint32_t) = (void *)ADDR_Heap_Allocate;
    for (; *size >= 1024 * 1024; *size -= 512 * 1024) {
        arena = allocate(*size);
        if (arena) {
            system_arena = true;
            return arena;
        }
    }
    return NULL;
#endif
}
#else
static _Alignas(8) uint8_t arena[JAVA_HEAP_BYTES];

uint8_t *eapp_java_heap(size_t *size)
{
    return *size == sizeof arena ? arena : NULL;
}
#endif

static jmp_buf callback;
static bool started;
struct archive_cache {
    void *data;
    bool system_heap;
};
static struct archive_cache classlib_data, game_data;
static char error[256];
static _Alignas(4) uint16_t screen[EAPP_SCREEN_WIDTH * EAPP_SCREEN_HEIGHT];
static bool presented;
static uint16_t *frame_pixels;
static uint32_t present_count;
static NjEvent pending;
static bool has_event;
static uint32_t paused_at, paused_ms;
static bool paused;

int64_t pal_time_ms(void)
{
    return (paused ? paused_at : eapp_ticks_ms()) - paused_ms;
}
int64_t pal_epoch_ms(void) { return 946684800000LL + pal_time_ms(); }

void eapp_libc_write(const char *text, size_t size)
{
    char line[128];
    if (size >= sizeof line) size = sizeof line - 1;
    memcpy(line, text, size);
    line[size] = 0;
    eapp_log(line);
}
static char exception[256];
static size_t exception_length;

void pal_console_write(const char *text, int length)
{
    if (vm.uncaught && length > 0) {
        size_t n = (size_t)length;
        if (n > sizeof exception - 1 - exception_length)
            n = sizeof exception - 1 - exception_length;
        memcpy(exception + exception_length, text, n);
        exception_length += n;
        exception[exception_length] = 0;
    }
    eapp_libc_write(text, length);
}
void pal_fatal(const char *message)
{
    eapp_format(error, sizeof error, "%s", message);
    eapp_log(message);
    longjmp(callback, 1);
}
void eapp_libc_exit(int status)
{
    if (status) pal_fatal("Java runtime stopped");
    eapp_request_exit();
    longjmp(callback, 1);
}

void pal_screen_size(int *w, int *h) { *w = PHONE_WIDTH; *h = PHONE_HEIGHT; }

/* Aligned block assignments use ARM's load/store-multiple instructions. */
typedef struct __attribute__((may_alias)) {
    uint32_t words[8];
} screen_block;

static void copy_screen(uint16_t *dst, const uint16_t *src)
{
    const size_t bytes = sizeof screen;
    if (((uintptr_t)dst | (uintptr_t)src) & 3u) {
        memcpy(dst, src, bytes);
        return;
    }

    _Static_assert(sizeof screen % sizeof(screen_block) == 0, "whole screen blocks");
    screen_block *out = (void *)dst;
    const screen_block *in = (const void *)src;
    for (size_t i = 0; i < bytes / sizeof *out; i++)
        out[i] = in[i];
}

/* Snapshot each completed frame even when Java starts the next paint inside
 * this VM slice. Both destinations can share the same source read. */
static void present_full_screen(const uint16_t *pixels)
{
    PROFILE_SCOPE(PROFILE_SCREEN);
    if (!frame_pixels || (((uintptr_t)frame_pixels | (uintptr_t)pixels) & 3u)) {
        copy_screen(screen, pixels);
        if (frame_pixels) copy_screen(frame_pixels, screen);
        return;
    }
    typedef struct __attribute__((may_alias)) { uint32_t words[4]; } pixel_block;
    const pixel_block *restrict src = (const void *)pixels;
    pixel_block *restrict cache = (void *)screen;
    pixel_block *restrict out = (void *)frame_pixels;
    for (size_t i = 0; i < sizeof screen / sizeof *src; i++) {
        cache[i] = src[i];
        out[i] = src[i];
    }
}

void pal_present(const uint16_t *pixels, int width, int height)
{
    if (width != PHONE_WIDTH || height != PHONE_HEIGHT) return;
    if (PHONE_WIDTH == EAPP_SCREEN_WIDTH && PHONE_HEIGHT == EAPP_SCREEN_HEIGHT) {
        present_full_screen(pixels);
    } else {
        const int fit_width = EAPP_SCREEN_HEIGHT * PHONE_WIDTH / PHONE_HEIGHT;
        const int w = fit_width < EAPP_SCREEN_WIDTH ? fit_width : EAPP_SCREEN_WIDTH;
        const int h = w * PHONE_HEIGHT / PHONE_WIDTH;
        const int left = (EAPP_SCREEN_WIDTH - w) / 2;
        const int top = (EAPP_SCREEN_HEIGHT - h) / 2;
        for (int y = 0; y < h; y++) {
            const uint16_t *src = pixels + (y * PHONE_HEIGHT / h) * PHONE_WIDTH;
            uint16_t *dst = screen + (top + y) * EAPP_SCREEN_WIDTH + left;
            for (int x = 0; x < w; x++) dst[x] = src[x * PHONE_WIDTH / w];
        }
    }
    profile_present();
    present_count++;
    presented = true;
}

uint32_t game_present_count(void) { return present_count; }

void pal_soft_labels(const char *left, const char *right) { (void)left; (void)right; }
bool pal_poll_event(NjEvent *out)
{
    if (!has_event) return false;
    *out = pending;
    has_event = false;
    return true;
}

void send_key(int key, int type)
{
    pending.type = type;
    pending.a = key;
    has_event = true;
    midp_poll();
}

#ifndef J2ME_JAR_CACHE_KIB
#define J2ME_JAR_CACHE_KIB 256
#endif

static void release_archive(struct archive_cache *cache)
{
    if (cache->system_heap) {
        void (*release)(void *) = (void *)ADDR_Heap_Free;
        release(cache->data);
    } else {
        eapp_free(cache->data);
    }
    *cache = (struct archive_cache){0};
}

static Zip *archive(const char *name, struct archive_cache *cache, uint32_t cache_kib)
{
    struct eapp_file *file = eapp_file_open(name);
    if (!file) pal_fatal(name);
    uint32_t size = eapp_file_size(file);
    if (size <= cache_kib * 1024) {
        cache->data = eapp_alloc(size);
        if (!cache->data && size > 256 * 1024) {
            void *(*allocate)(uint32_t) = (void *)ADDR_Heap_Allocate;
            cache->data = allocate(size);
            cache->system_heap = cache->data != NULL;
        }
    }
    if (!cache->data) {
        eapp_file_close(file);
        Zip *zip = zip_open_file(name);
        if (!zip) pal_fatal(name);
        return zip;
    }
    int bytes = eapp_file_read(file, cache->data, size);
    eapp_file_close(file);
    if (bytes != (int)size) pal_fatal(name);
    Zip *zip = zip_open_mem(cache->data, size);
    if (!zip) pal_fatal(name);
    return zip;
}

static void frame(const struct eapp_frame *frame)
{
    frame_pixels = NULL;
    const struct eapp_framebuffer *fb = &frame->framebuffer;
    if (!fb->pixels) return;
    if (error[0]) {
        eapp_clear(fb, 0);
        eapp_draw_text_wrapped(fb, 8, 8, 304, 12, error, 0xffff, 1);
        if (frame->held & EAPP_HELD(EAPP_BUTTON_MENU)) eapp_request_exit();
        return;
    }

    int stack_base;
    heap_set_stack_base(&stack_base);
    if (setjmp(callback)) {
        profile_pause();
        return;
    }
    if (!paused) profile_resume();
    PROFILE_CALLBACK();
    if (!started) {
        const VMOptions options = {.heap_size = JAVA_HEAP_BYTES, .stack_slots = 4096, .max_frames = 256};
        vm_init(&options);
        midp_init();
        game_register_natives();
        res_set_system(archive("classlib.jar", &classlib_data, 256));
        res_add_app_zip(archive("game.jar", &game_data, J2ME_JAR_CACHE_KIB));
        const char *args[] = {"-midlet", ""};
        if (!vm_boot(args, 2)) pal_fatal("Cannot start MIDlet");
        started = true;
    }

    if (!game_before_frame(frame)) {
        profile_pause();
        timing_pause();
        if (!paused) {
            paused_at = eapp_ticks_ms();
            paused = true;
            audio_pause();
        }
        return;
    }
    if (paused) {
        paused_ms += eapp_ticks_ms() - paused_at;
        paused = false;
        audio_resume();
        profile_resume();
    }
    uint32_t start = eapp_ticks_ms();
    if (PHONE_WIDTH == EAPP_SCREEN_WIDTH && PHONE_HEIGHT == EAPP_SCREEN_HEIGHT &&
        fb->stride_pixels == EAPP_SCREEN_WIDTH)
        frame_pixels = fb->pixels;
#ifdef J2ME_FRAME_TIMING
    uint32_t frames_before = present_count, slept = 0;
#endif
    presented = false;
    do {
        uint32_t sleep_ms = 0;
        int state = vm_frame_slice(&sleep_ms);
        if (vm.uncaught) pal_fatal(exception[0] ? exception : "Uncaught Java exception");
        if (state >= 0) {
            if (state) pal_fatal("MIDlet terminated with an exception");
            eapp_request_exit();
            return;
        }
        if (state == -1) {
            uint32_t elapsed = eapp_ticks_ms() - start;
            if (presented || elapsed >= J2ME_FRAME_BUDGET_MS || sleep_ms > J2ME_FRAME_BUDGET_MS - elapsed) break;
            if (sleep_ms) {
                PROFILE_SCOPE(PROFILE_SLEEP);
                eapp_sleep_ms(sleep_ms);
#ifdef J2ME_FRAME_TIMING
                slept += eapp_ticks_ms() - (start + elapsed);
#endif
            }
        }
    } while (!presented && eapp_ticks_ms() - start < J2ME_FRAME_BUDGET_MS);

#ifdef J2ME_FRAME_TIMING
    uint32_t vm_end = eapp_ticks_ms();
#endif
    {
        PROFILE_SCOPE(PROFILE_AUDIO);
        audio_pump();
    }
#ifdef J2ME_FRAME_TIMING
    uint32_t audio_end = eapp_ticks_ms();
#endif
    game_after_frame();
    bool copied = frame_pixels && presented;
    frame_pixels = NULL;
    if (!copied && fb->stride_pixels == EAPP_SCREEN_WIDTH) {
        PROFILE_SCOPE(PROFILE_SCREEN);
        copy_screen(fb->pixels, screen);
    } else if (!copied) {
        PROFILE_SCOPE(PROFILE_SCREEN);
        for (unsigned y = 0; y < EAPP_SCREEN_HEIGHT; y++)
            memcpy(fb->pixels + y * fb->stride_pixels, screen + y * EAPP_SCREEN_WIDTH,
                   EAPP_SCREEN_WIDTH * sizeof(uint16_t));
    }
    timing_finish(start, vm_end, audio_end, slept, present_count - frames_before);
}

static void shutdown(void)
{
    frame_pixels = NULL;
    audio_close();
    timing_save();
    profile_save();
    if (started && !error[0]) {
        midp_shutdown();
        vm_shutdown();
    }
#ifdef J2ME_LARGE_HEAP
    if (system_arena) {
        void (*release)(void *) = (void *)ADDR_Heap_Free;
        release(arena);
    } else {
        eapp_free(arena);
    }
#ifdef J2ME_GROWABLE_HEAP
    while (extra_count) {
        unsigned i = --extra_count;
        if (extra_arenas[i].system_heap) {
            void (*release)(void *) = (void *)ADDR_Heap_Free;
            release(extra_arenas[i].data);
        } else {
            eapp_free(extra_arenas[i].data);
        }
    }
#endif
    arena = NULL;
    system_arena = false;
#endif
    release_archive(&game_data);
    release_archive(&classlib_data);
    game_reset();
    started = false;
}

uint32_t wheel_buttons(void)
{
    /* Simultaneous wheel clicks may arrive as a single host event. */
    return *(const volatile uint32_t *)(ADDR_WheelState + WheelState_buttons);
}

static void input(const struct eapp_input_event *event)
{
    if (started && !error[0]) game_input(event);
}

const struct eapp eapp_application = {
    .input = input, .frame = frame, .shutdown = shutdown, .handles_music_buttons = 1
};
