#include "api.h"
#include "display.h"
#ifdef PHONE_TIMING
#include "timing.h"
#endif
#include "controls.h"
#include "osos-2.0.5.h"
#include <stdarg.h>
#include "eapp_draw.h"
#include <string.h>
int game_status;
unsigned frames;
#ifndef OUTPUT_CAPACITY
#define OUTPUT_CAPACITY 1536
#endif
char game_output[OUTPUT_CAPACITY];
unsigned output_size;
char phone_heap_note[40];
static int module_in_game_heap;
#ifdef PHONE_TIMING
static unsigned console_revision = 1, saved_console_revision;
static unsigned min_cpu_divider, max_cpu_divider;

static unsigned launch_heap_kib;
static char drive_model[41];

static void capture_launch_memory(void)
{
    uint8_t *heap = *(uint8_t *volatile *)ADDR_MainHeap;
    if (heap) launch_heap_kib = *(volatile uint32_t *)(heap + MainHeap_free_bytes) / 1024;
    const volatile uint16_t *identify = (const volatile uint16_t *)ADDR_ATA_Identify;
    for (unsigned i = 0; i < 20; ++i) {
        uint16_t word = identify[27 + i];
        drive_model[i * 2] = (char)(word >> 8);
        drive_model[i * 2 + 1] = (char)word;
    }
    for (int i = 39; i >= 0 && drive_model[i] == ' '; --i) drive_model[i] = 0;
}

static void sample_cpu_divider(void)
{
    uint32_t clkcon1 = *(const volatile uint32_t *)0x3c500004;
    unsigned divider = (clkcon1 & (1u << 30)) ? 2 * (((clkcon1 >> 24) & 31u) + 1) : 1;
    if (!min_cpu_divider || divider < min_cpu_divider) {
        min_cpu_divider = divider;
        ++console_revision;
    }
    if (divider > max_cpu_divider) {
        max_cpu_divider = divider;
        ++console_revision;
    }
}
#endif
static unsigned oom_match;
static int oom_pending, oom_saved;

static unsigned length(const char *s) { unsigned i=0; while (s[i]) ++i; return i; }

static int save_output(const char *name)
{
#ifdef PHONE_TIMING
    char message[sizeof phone_heap_note + 192 + sizeof game_output];
#else
    char message[sizeof phone_heap_note + sizeof game_output];
#endif
    unsigned prefix = length(phone_heap_note);
    memcpy(message, phone_heap_note, prefix);
#ifdef PHONE_TIMING
    prefix += eapp_format(message + prefix, 192,
                          "Module heap: %s\nFree system heap at launch: %u KiB\n"
                          "ATA model: %s\nCPU divider range: %u..%u\n",
                          module_in_game_heap ? "game" : "system", launch_heap_kib,
                          drive_model, min_cpu_divider, max_cpu_divider);
#endif
    memcpy(message + prefix, game_output, output_size);
    return eapp_data_write(name, message, prefix + output_size);
}
void ipod_report(int code) { game_status = code; }
void ipod_print(const char *text, unsigned n)
{
    if (n > sizeof(game_output)-1) {
        text += n-(sizeof(game_output)-1);
        n = sizeof(game_output)-1;
    }
    if (n + output_size >= sizeof(game_output)) {
        unsigned drop = n + output_size + 1 - sizeof(game_output);
        memmove(game_output, game_output+drop, output_size-drop);
        output_size -= drop;
    }
    if (!oom_pending && !oom_saved) {
        static const char oom[] = "OutOfMemoryError";
        for (unsigned i = 0; i < n; ++i) {
            if (text[i] == oom[oom_match]) ++oom_match;
            else oom_match = text[i] == oom[0];
            if (oom_match == sizeof oom - 1) {
                oom_pending = 1;
                break;
            }
        }
    }
    memcpy(game_output+output_size,text,n);
    output_size += n;
    game_output[output_size] = 0;
#ifdef PHONE_TIMING
    ++console_revision;
#endif
}
extern void ipod_switch(void **save, void **resume);
static void *game_sp, *host_sp;
enum { GAME_STACK_BYTES = 64 * 1024 };
static uint8_t *game_stack;
static const struct phone_game *game;
enum { RUNNING, FAILED, EXITING };
static int state;
static uint32_t deadline, resumed_at;
static int presented, pace_presents;
#ifdef PHONE_TIMING
static uint32_t timer_wait_us;
#endif
static int keys[32], actions[32];
static unsigned head, tail;
uint32_t wheel_buttons(void) { return *(const volatile uint32_t *)(ADDR_WheelState+WheelState_buttons); }
uint32_t game_present_count(void) { return frames; }
void send_key(int key,int type)
{
    if (head-tail>=32 || (type!=EV_KEY_DOWN && type!=EV_KEY_UP)) return;
    keys[head%32]=key;
    actions[head%32]=type;
    ++head;
}
static int next_key(int *key,int *action)
{
    if (head==tail) return 0;
    *key=keys[tail%32]; *action=actions[tail%32]; ++tail; return 1;
}
static void idle(long long ms)
{
    uint32_t now=eapp_ticks_ms();
    /* The VM rechecks its timers on return. A one-millisecond wait should
       not consume an entire host frame. Bound polling when the game is idle. */
    if (ms>0 && ms<=2 && now-resumed_at<16) return;
    /* Return to the OS for long waits. A short timer before the first paint
       can finish within this callback instead of missing a full host refresh. */
    if (pace_presents && frames && ms > 0 && ms <= 24 &&
        now - resumed_at + (unsigned)ms <= 28) {
#ifdef PHONE_TIMING
        uint32_t start = phone_time_us();
#endif
        eapp_sleep_ms((unsigned)ms);
#ifdef PHONE_TIMING
        timer_wait_us += phone_time_us() - start;
#endif
        return;
    }
    deadline=now+(ms<0 ? 16u : ms>1000 ? 1000u : (unsigned)ms);
    ipod_switch(&game_sp,&host_sp);
}
static void present(const unsigned short *pixels,int w,int h)
{
    /* Let Java start its frame timer in this callback. Yield before a second
       paint so every completed image still reaches a separate host surface. */
    if (presented) {
        deadline = 0;
        ipod_switch(&game_sp, &host_sp);
    }
    phone_display_present(pixels, w, h);
    ++frames;
    if (pace_presents) {
        deadline = 0;
        ipod_switch(&game_sp, &host_sp);
    } else {
        presented = 1;
    }
}
#ifdef PHONE_MEDIA
/* The compact SF2 sample data fits in the unused part of the 1 MiB eApp image. */
_Alignas(8) unsigned char phone_sample_storage[PHONE_SAMPLE_STORAGE_BYTES];
#endif
static void *module_storage;
void *ipod_module_alloc(size_t bytes)
{
    void *(*alloc)(uint32_t) = (void *)ADDR_Heap_Allocate;
    module_storage = eapp_alloc(bytes);
    module_in_game_heap = module_storage != NULL;
    if (!module_storage) module_storage = alloc(bytes);
    return module_storage;
}
void ipod_module_free(void *ptr)
{
    if (!ptr) return;
    void (*release)(void *) = (void *)ADDR_Heap_Free;
    if (module_in_game_heap) eapp_free(ptr);
    else release(ptr);
    module_storage = NULL;
}
void ipod_loader_log(const char *fmt,...)
{
    va_list ap; va_start(ap,fmt);
    const char *path = va_arg(ap,const char*);
    ipod_print(path,length(path));
    if (length(fmt)==6 && fmt[4]=='%') {
        const char *reason=va_arg(ap,const char*);
        ipod_print(reason,length(reason));
    } else ipod_print(fmt,length(fmt));
    va_end(ap);
}
#ifdef PHONE_TIMING
static void save_trace(void)
{
    if (saved_console_revision != console_revision && save_output("console.log") == 0)
        saved_console_revision = console_revision;
    phone_timing_save();
}
#endif
static void shutdown(void) {
#ifdef PHONE_TIMING
    save_trace();
#endif
#ifdef PHONE_MEDIA
    extern void ipod_audio_stop(void);
    ipod_audio_stop();
#endif
    if (game) game->stop();
    ipod_module_free(module_storage);
    eapp_free(game_stack);
    game_stack = NULL;
}
#ifdef PHONE_MEDIA
static struct eapp_sound_stream *stream;
static void (*render_audio)(int16_t *, int);
int ipod_audio_start(void (*render)(int16_t *, int))
{
    if (!stream) stream = eapp_sound_stream_create(22050, 1, 16, 4096);
    render_audio = render;
    return stream ? 0 : -1;
}
void ipod_audio_stop(void)
{
    if (stream) eapp_sound_stream_free(stream);
    stream = NULL;
    render_audio = NULL;
}
static void audio_pump(void)
{
    if (!stream && render_audio) ipod_audio_start(render_audio);
    if (!stream) return;
    unsigned space = eapp_sound_stream_space(stream);
    static int16_t block[3072];
    if (space > 1024) {
        unsigned n = space - 1024;
        if (n > sizeof block / sizeof *block) n = sizeof block / sizeof *block;
        render_audio(block, n);
        eapp_sound_stream_write(stream, block, n);
    }
}
#endif
static const struct phone_host services={present,idle,next_key};
static void enter(void)
{
    game->start(&services);
    if (frames && !game_status) {
        state = EXITING;
        eapp_request_exit();
    } else {
        state = FAILED;
        save_output("launch.log");
    }
    ipod_switch(&game_sp,&host_sp);
}
static void frame(const struct eapp_frame *f)
{
    if (!game && state == RUNNING) {
        pace_presents = load_bindings();
#ifdef PHONE_TIMING
        capture_launch_memory();
#endif
        game_stack = eapp_alloc(GAME_STACK_BYTES);
        if (game_stack) game = eapp_module_load("midp.emod");
        if (!game) {
            const char *reason = game_stack ? "Cannot load phoneME" : "Cannot allocate phoneME stack";
            state = FAILED;
            ipod_print(reason, length(reason));
            save_output("launch.log");
        } else {
            uintptr_t top = (uintptr_t)(game_stack + GAME_STACK_BYTES) & ~(uintptr_t)7;
            uintptr_t *sp = (uintptr_t *)top - 10;
            memset(sp, 0, 10 * sizeof *sp);
            sp[9] = (uintptr_t)enter;
            game_sp = sp;
        }
    }
    if (state == RUNNING && !game_before_frame(f)) {
#ifdef PHONE_MEDIA
        if (stream) {
            eapp_sound_stream_free(stream);
            stream = NULL;
        }
#endif
#ifdef PHONE_TIMING
        save_trace();
#endif
        return;
    }
#ifdef PHONE_TIMING
    sample_cpu_divider();
    timer_wait_us = 0;
    uint32_t begin = phone_time_us();
#endif
    if (state == RUNNING && (head!=tail || !deadline || (int32_t)(f->ticks_ms-deadline)>=0))
    {
        resumed_at=eapp_ticks_ms();
        presented=0;
        ipod_switch(&host_sp,&game_sp);
    }
    if (state == EXITING) return;
    if (oom_pending) {
        save_output("launch.log");
        oom_saved = 1;
        oom_pending = 0;
    }
#ifdef PHONE_TIMING
    uint32_t before_audio = phone_time_us();
#endif
#ifdef PHONE_MEDIA
    if (state == RUNNING) audio_pump();
#endif
#ifdef PHONE_TIMING
    uint32_t before_display = phone_time_us();
#endif
    phone_display_draw(&f->framebuffer);
#ifdef PHONE_TIMING
    phone_timing_record(begin, frames, f->held, before_audio-begin, before_display-before_audio, phone_time_us()-before_display, timer_wait_us);
#endif
    if (!frames || state == FAILED) {
        const char *last = game_output + output_size;
        unsigned lines = 0;
        while (last > game_output) {
            if (last[-1] == '\n' && ++lines > 12) break;
            --last;
        }
        eapp_draw_text_wrapped(&f->framebuffer, 8, 8, f->framebuffer.width - 16,
                               10, last, 0xffff, 1);
    }
    if (state == FAILED && f->held & EAPP_HELD(EAPP_BUTTON_MENU)) eapp_request_exit();
}
const struct eapp eapp_application={.input=game_input,.frame=frame,.shutdown=shutdown,.handles_music_buttons=1};
